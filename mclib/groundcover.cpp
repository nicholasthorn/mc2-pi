// groundcover.cpp -- render-only ground cover round the camera: stones from
// pebbles to boulders, grass tufts and small bushes (GROUND-DETAIL.md, layer
// a). ground_scatter.h places them from map position; this keeps them in
// 24 m blocks round the camera's ground point, and draws eight small meshes
// (four stones, four tufts) instanced, lit and fogged as the mechs are.
//
// Reads the map, never writes it, and uses no shared random numbers: the
// game state (and -deterministic's checksum) is untouched.

#include "groundcover.h"
#include "ground_scatter.h"

#include "terrain.h"
#include "camera.h"
#include "move.h"
#include "tgl.h"
#include "txmmgr.h"
#include "render_options.h"
#include <gameos.hpp>
#include <utils/mc2log.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>
#include <vector>

extern float worldUnitsPerMeter;
extern CameraPtr eye;
extern MissionMapPtr GameMap;

mat4 gos2my(const glm::mat4& m);	// txmmgr.cpp

namespace ground_cover {

namespace {

using ground_scatter::Ground;
using ground_scatter::Item;
using ground_scatter::Kind;
using ground_scatter::TerrainKind;

// --- the meshes: unit shapes in the game's frame, z up

struct MeshVertex
{
	float pos[3];
	float normal[3];
};

struct Instance
{
	float at[4];		// world x, y, z, size (world units)
	float shape[4];		// cos yaw, height scale, reach (world units), sin yaw
	uint8_t color[4];	// RGB, and A: 255 a solid, 0 a blade (lit from both sides)
};
static_assert(sizeof(Instance) == 36, "the instance layout below assumes it");

constexpr int VARIANTS = 4;
constexpr int STONE = 0;			// models 0..3
constexpr int TUFT = VARIANTS;		// models 4..7
constexpr int MODELS = 2 * VARIANTS;

const float ICO_T = 1.618034f;
const glm::vec3 ICO_V[12] = {
	{-1, ICO_T, 0}, {1, ICO_T, 0}, {-1, -ICO_T, 0}, {1, -ICO_T, 0},
	{0, -1, ICO_T}, {0, 1, ICO_T}, {0, -1, -ICO_T}, {0, 1, -ICO_T},
	{ICO_T, 0, -1}, {ICO_T, 0, 1}, {-ICO_T, 0, -1}, {-ICO_T, 0, 1}};
const int ICO_F[20][3] = {
	{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
	{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};

void addTriangle (std::vector<MeshVertex>& v, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& outward)
{
	glm::vec3 n = glm::cross(b - a, c - a);
	const float len = glm::length(n);
	n = (len > 1e-6f) ? n * (1.0f / len) : glm::vec3(0.0f, 0.0f, 1.0f);
	if (glm::dot(n, outward) < 0.0f)
		n = -n;
	for (const glm::vec3& p : { a, b, c })
		v.push_back(MeshVertex{ { p.x, p.y, p.z }, { n.x, n.y, n.z } });
}

// A stone: an icosahedron with its corners pulled in and out, one unit
// across, sitting a quarter sunk; flat shaded
void buildStone (std::vector<MeshVertex>& v, int variant)
{
	uint32_t h = ground_scatter::hash32(0x5701u + static_cast<uint32_t>(variant) * 977u);
	glm::vec3 p[12];
	for (int i = 0; i < 12; ++i)
	{
		const float j = 0.7f + 0.55f * ground_scatter::roll(h);
		p[i] = glm::normalize(ICO_V[i]) * (0.5f * j);
	}
	for (const auto& f : ICO_F)
	{
		const glm::vec3 mid = (p[f[0]] + p[f[1]] + p[f[2]]) * (1.0f / 3.0f);
		const glm::vec3 down(0.0f, 0.0f, -0.125f);
		addTriangle(v, p[f[0]] + down, p[f[1]] + down, p[f[2]] + down, mid);
	}
}

// A grass tuft: six blades leaning out, one unit high
void buildTuft (std::vector<MeshVertex>& v, int variant)
{
	uint32_t h = ground_scatter::hash32(0x7af7u + static_cast<uint32_t>(variant) * 613u);
	for (int b = 0; b < 6; ++b)
	{
		const float a = static_cast<float>(b) * 1.047f + ground_scatter::roll(h);
		const float lean = 0.25f + 0.35f * ground_scatter::roll(h);
		const float width = 0.06f;
		const glm::vec3 dir(std::cos(a), std::sin(a), 0.0f);
		const glm::vec3 side(-dir.y, dir.x, 0.0f);
		const glm::vec3 root = dir * 0.08f;
		const glm::vec3 tip = root + dir * lean + glm::vec3(0.0f, 0.0f, 0.7f + 0.3f * ground_scatter::roll(h));
		addTriangle(v, root - side * width, root + side * width, tip, glm::vec3(0.0f, 0.0f, 1.0f));
	}
}

// --- the GPU side

struct Gpu
{
	HGOSBUFFER vb = nullptr;
	HGOSBUFFER ib[MODELS] = {};
	HGOSVERTEXDECLARATION vdecl = nullptr;
	HGOSVERTEXDECLARATION idecl = nullptr;
	HGOSBUFFER instances = nullptr;
	// the count the buffer was made with: gos_UpdateBuffer reallocates the GL
	// store to each upload's size, but checks it against this
	uint32_t capacity = 0;

	bool ready () const { return vb != nullptr; }

	void create ()
	{
		std::vector<MeshVertex> verts;
		std::vector<uint16_t> index[MODELS];
		for (int m = 0; m < MODELS; ++m)
		{
			const size_t first = verts.size();
			if (m < TUFT)
				buildStone(verts, m - STONE);
			else
				buildTuft(verts, m - TUFT);
			for (size_t i = first; i < verts.size(); ++i)
				index[m].push_back(static_cast<uint16_t>(i));
		}
		vb = gos_CreateBuffer(gosBUFFER_TYPE::VERTEX, gosBUFFER_USAGE::STATIC_DRAW, sizeof(MeshVertex),
							  static_cast<uint32_t>(verts.size()), verts.data());
		for (int m = 0; m < MODELS; ++m)
			ib[m] = gos_CreateBuffer(gosBUFFER_TYPE::INDEX, gosBUFFER_USAGE::STATIC_DRAW, sizeof(uint16_t),
									 static_cast<uint32_t>(index[m].size()), index[m].data());

		gosVERTEX_FORMAT_RECORD mesh[] = {
			{ 0, 3, false, sizeof(MeshVertex), 0, gosVERTEX_ATTRIB_TYPE::FLOAT },
			{ 1, 3, false, sizeof(MeshVertex), 12, gosVERTEX_ATTRIB_TYPE::FLOAT },
		};
		vdecl = gos_CreateVertexDeclaration(mesh, 2);
		gosVERTEX_FORMAT_RECORD inst[] = {
			{ 4, 4, false, sizeof(Instance), 0, gosVERTEX_ATTRIB_TYPE::FLOAT },
			{ 5, 4, false, sizeof(Instance), 16, gosVERTEX_ATTRIB_TYPE::FLOAT },
			{ 6, 4, true, sizeof(Instance), 32, gosVERTEX_ATTRIB_TYPE::UNSIGNED_BYTE },
		};
		idecl = gos_CreateVertexDeclaration(inst, 3);
	}

	void upload (const std::vector<Instance>& all)
	{
		if (all.empty())
			return;
		if (all.size() > capacity)
		{
			if (instances)
				gos_DestroyBuffer(instances);
			capacity = static_cast<uint32_t>(all.size() + all.size() / 2);
			instances = gos_CreateBuffer(gosBUFFER_TYPE::VERTEX, gosBUFFER_USAGE::DYNAMIC_DRAW, sizeof(Instance), capacity, nullptr);
		}
		gos_UpdateBuffer(instances, const_cast<Instance*>(all.data()), 0, all.size() * sizeof(Instance));
	}

	void destroy ()
	{
		if (!vb)
			return;
		gos_DestroyBuffer(vb);
		for (HGOSBUFFER& b : ib)
			gos_DestroyBuffer(b);
		gos_DestroyVertexDeclaration(vdecl);
		gos_DestroyVertexDeclaration(idecl);
		if (instances)
			gos_DestroyBuffer(instances);
		*this = Gpu();
	}
};

Gpu g_gpu;

// --- placement, by 24 m block, in two layers: pebbles and tufts are drawn
// only near, so they are placed only near; rocks, boulders and bushes far

constexpr float CELL_METRES = 3.0f;
constexpr int BLOCK_CELLS = 8;
// how far the ground point may move before the instances are gathered again
constexpr float REGATHER_METRES = 4.0f;
constexpr int LAYERS = 2;

int layerOf (Kind k)
{
	return (k == Kind::Pebble || k == Kind::Tuft) ? 0 : 1;
}

struct Tuning
{
	float reach[ground_scatter::KIND_COUNT];	// metres
	float density;
};

const Tuning& tuning (int level)
{
	//                    pebble rock    boulder tuft   bush
	static const Tuning high{{ 60.0f, 160.0f, 300.0f, 90.0f, 250.0f }, 1.0f};
	static const Tuning low {{ 35.0f,  90.0f, 180.0f, 50.0f, 140.0f }, 0.6f};
	return level >= 2 ? high : low;
}

// the furthest reach of a layer's kinds, metres
float layerReach (const Tuning& t, int layer)
{
	float r = 0.0f;
	for (int k = 0; k < ground_scatter::KIND_COUNT; ++k)
		if (layerOf(static_cast<Kind>(k)) == layer)
			r = std::max(r, t.reach[k]);
	return r;
}

struct Block
{
	std::vector<Instance> items[MODELS];
};

struct Cache
{
	std::unordered_map<uint64_t, Block> blocks[LAYERS];
	const void* map = nullptr;		// the Terrain the blocks are of
	int level = -1;
	uint32_t seed = 0;
	glm::vec2 focus{ 1e30f, 1e30f };	// where they were last gathered round
	std::vector<Instance> all;		// gathered, model by model
	uint32_t start[MODELS] = {};
	uint32_t count[MODELS] = {};
	int frames = 0;
	bool warned = false;	// the material is missing

	bool stale (int lvl) const { return map != land || level != lvl; }
};

Cache g_cache;

uint64_t blockKey (int32_t bx, int32_t by)
{
	return (static_cast<uint64_t>(static_cast<uint32_t>(bx)) << 32) | static_cast<uint32_t>(by);
}

TerrainKind terrainKind (unsigned long t)
{
	switch (t)
	{
		case MC_GRASS_TYPE:			return TerrainKind::Grass;
		case MC_MOSS_TYPE:			return TerrainKind::Moss;
		case MC_FORESTFLOOR_TYPE:	return TerrainKind::ForestFloor;
		case MC_TUNDRA_TYPE:		return TerrainKind::Tundra;
		case MC_MUD_TYPE:			return TerrainKind::Mud;
		case MC_DIRT_TYPE:			return TerrainKind::Dirt;
		case MC_ASH_TYPE:			return TerrainKind::Ash;
		case MC_MOUNTAIN_TYPE:		return TerrainKind::Mountain;
		case MC_CLIFF_TYPE:			return TerrainKind::Cliff;
		default:					return TerrainKind::Other;	// water, concrete, cement, slime
	}
}

// The movement map's cell under p, or false off the map
bool mapCell (const glm::vec3& p, int& r, int& c)
{
	if (!GameMap || !GameMap->map)
		return false;
	land->worldToCell(p, r, c);
	return r >= 0 && c >= 0 && r < GameMap->height && c < GameMap->width;
}

Ground groundAt (const glm::vec3& p)
{
	int r = 0, c = 0;
	if (!mapCell(p, r, c))
		return Ground::None;
	return ground_scatter::groundClass(terrainKind(GameMap->getTerrain(r, c)));
}

// Kept off roads, buildings, walls and anything a unit cannot cross
bool spotFree (const glm::vec3& p)
{
	int r = 0, c = 0;
	if (!mapCell(p, r, c))
		return false;
	return GameMap->getPassable(r, c) && !GameMap->getRoad(r, c);
}

void colorBytes (Instance& in, const glm::vec3& c, bool blade)
{
	const glm::vec3 k = glm::clamp(c, 0.0f, 1.0f) * 255.0f + 0.5f;
	in.color[0] = static_cast<uint8_t>(k.r);
	in.color[1] = static_cast<uint8_t>(k.g);
	in.color[2] = static_cast<uint8_t>(k.b);
	in.color[3] = blade ? 0 : 255;
}

Block buildBlock (int32_t bx, int32_t by, int layer, const Tuning& t, uint32_t seed)
{
	Block b;
	const float m = worldUnitsPerMeter;
	const float cell = CELL_METRES * m;
	const float x0 = Terrain::mapTopLeft3d.x, y0 = Terrain::mapTopLeft3d.y;
	const float side = Terrain::worldUnitsMapSide;
	const float water = land->getWaterElevation();
	for (int j = 0; j < BLOCK_CELLS; ++j)
	{
		for (int i = 0; i < BLOCK_CELLS; ++i)
		{
			const int32_t cx = bx * BLOCK_CELLS + i, cy = by * BLOCK_CELLS + j;
			const float ex = x0 + static_cast<float>(cx) * cell, ey = y0 + static_cast<float>(cy) * cell;
			if (ex < x0 || ex + cell > x0 + side || ey + cell > y0 || ey < y0 - side)
				continue;
			const Ground g = groundAt(glm::vec3(ex + 0.5f * cell, ey + 0.5f * cell, 0.0f));
			if (g == Ground::None)
				continue;
			ground_scatter::itemsInCell(cx, cy, ex, ey, cell, g, t.density, seed, [&](const Item& it)
			{
				if (layerOf(it.kind) != layer)
					return;
				glm::vec3 at(it.x, it.y, 0.0f);
				if (!spotFree(at))
					return;
				at.z = land->getTerrainElevation(at);
				if (at.z < water)		// Terrain::getWater's test, without a second elevation
					return;
				Instance in;
				in.at[0] = at.x; in.at[1] = at.y; in.at[2] = at.z;
				in.at[3] = it.size * m;
				in.shape[0] = std::cos(it.yaw);
				in.shape[2] = t.reach[static_cast<int>(it.kind)] * m;
				in.shape[3] = std::sin(it.yaw);
				const float tint = it.tint - 0.5f;
				const int variant = std::min(static_cast<int>(it.shape * VARIANTS), VARIANTS - 1);
				// a tuft, a bush (a stone's mesh, green) or a stone
				const bool tuft = it.kind == Kind::Tuft;
				const bool bush = it.kind == Kind::Bush;
				const int model = (tuft ? TUFT : STONE) + variant;
				in.shape[1] = tuft ? 1.0f : (bush || it.kind == Kind::Boulder) ? 0.6f : 0.45f;
				if (tuft)
					colorBytes(in, glm::vec3(0.36f + 0.15f * tint, 0.42f + 0.08f * tint, 0.16f), true);
				else if (bush)
					colorBytes(in, glm::vec3(0.30f + 0.06f * tint, 0.33f + 0.05f * tint, 0.16f), false);
				else
				{
					const glm::vec3 stone = (g == Ground::Rocky)
						? glm::vec3(0.50f, 0.47f, 0.43f) : glm::vec3(0.46f, 0.42f, 0.36f);
					colorBytes(in, stone * (1.0f + 0.35f * tint), false);
				}
				b.items[model].push_back(in);
			});
		}
	}
	return b;
}

void gather (const glm::vec3& focus, int level)
{
	Cache& c = g_cache;
	const float m = worldUnitsPerMeter;
	const Tuning& t = tuning(level);
	const uint32_t seed = ground_scatter::mapSeed(Terrain::terrainName ? Terrain::terrainName : "");

	if (c.stale(level) || c.seed != seed)
	{
		for (auto& layer : c.blocks)
			layer.clear();
		c.map = land;
		c.level = level;
		c.seed = seed;
	}

	const float margin = REGATHER_METRES * m;
	const float blockSide = CELL_METRES * m * BLOCK_CELLS;
	const float x0 = Terrain::mapTopLeft3d.x, y0 = Terrain::mapTopLeft3d.y;

	std::vector<const Block*> inReach;
	for (int layer = 0; layer < LAYERS; ++layer)
	{
		auto& blocks = c.blocks[layer];
		const float range = layerReach(t, layer) * m + margin;
		const int32_t bx0 = static_cast<int32_t>(std::floor((focus.x - range - x0) / blockSide));
		const int32_t bx1 = static_cast<int32_t>(std::floor((focus.x + range - x0) / blockSide));
		const int32_t by0 = static_cast<int32_t>(std::floor((focus.y - range - y0) / blockSide));
		const int32_t by1 = static_cast<int32_t>(std::floor((focus.y + range - y0) / blockSide));
		for (int32_t by = by0; by <= by1; ++by)
		{
			for (int32_t bx = bx0; bx <= bx1; ++bx)
			{
				// the block's nearest point to the focus
				const float nx = std::clamp(focus.x, x0 + bx * blockSide, x0 + (bx + 1) * blockSide);
				const float ny = std::clamp(focus.y, y0 + by * blockSide, y0 + (by + 1) * blockSide);
				if ((nx - focus.x) * (nx - focus.x) + (ny - focus.y) * (ny - focus.y) > range * range)
					continue;
				const uint64_t key = blockKey(bx, by);
				if (!blocks.count(key))
					blocks.emplace(key, buildBlock(bx, by, layer, t, seed));
				inReach.push_back(&blocks.at(key));	// stays put: the map moves no element
			}
		}

		// forget blocks well out of reach
		const float keep = range + 3.0f * blockSide;
		for (auto it = blocks.begin(); it != blocks.end();)
		{
			const uint64_t key = std::get<0>(*it);
			const int32_t bx = static_cast<int32_t>(key >> 32);
			const int32_t by = static_cast<int32_t>(static_cast<uint32_t>(key));
			const float cx = x0 + (bx + 0.5f) * blockSide - focus.x, cy = y0 + (by + 0.5f) * blockSide - focus.y;
			it = (cx * cx + cy * cy > keep * keep) ? blocks.erase(it) : std::next(it);
		}
	}

	// an item further than its reach from here, plus the margin, cannot be
	// within its reach of any focus before the next gathering
	c.all.clear();
	for (int model = 0; model < MODELS; ++model)
	{
		c.start[model] = static_cast<uint32_t>(c.all.size());
		for (const Block* b : inReach)
			for (const Instance& in : b->items[model])
			{
				const float dx = in.at[0] - focus.x, dy = in.at[1] - focus.y;
				const float r = in.shape[2] + margin;
				if (dx * dx + dy * dy <= r * r)
					c.all.push_back(in);
			}
		c.count[model] = static_cast<uint32_t>(c.all.size()) - c.start[model];
	}

	c.focus = glm::vec2(focus.x, focus.y);
	g_gpu.upload(c.all);
}

} // namespace

void render ()
{
	const int level = mc2::render_options::current().groundCover;
	if (level <= 0 || !eye || !land || !GameMap)
		return;

	if (!g_gpu.ready())
		g_gpu.create();

	// the point the camera looks at, on the ground
	const glm::vec3 focus = eye->getPosition();
	Cache& c = g_cache;
	const float moved = glm::length(glm::vec2(focus.x, focus.y) - c.focus);
	if (moved > REGATHER_METRES * worldUnitsPerMeter || c.stale(level))
		gather(focus, level);

	if ((c.frames++ % 300) == 0)
		MC2_LOG(Render, Debug, "[GROUNDCOVER] {} items, {} blocks", c.all.size(), c.blocks[0].size() + c.blocks[1].size());
	if (c.all.empty())
		return;

	HGOSRENDERMATERIAL mat = gos_getRenderMaterial("gos_ground_cover");
	if (!mat)
	{
		if (!c.warned)
			MC2_LOG(Render, Warn, "[GROUNDCOVER] no gos_ground_cover material: shaders/ is out of date");
		c.warned = true;
		return;
	}

	gos_SetRenderState(gos_State_Texture, 0);
	gos_SetRenderState(gos_State_AlphaTest, 0);
	gos_SetRenderState(gos_State_AlphaMode, gos_Alpha_OneZero);
	gos_SetRenderState(gos_State_ZCompare, 1);
	gos_SetRenderState(gos_State_ZWrite, 1);
	gos_SetRenderState(gos_State_Culling, gos_Cull_None);
	gos_ApplyRenderStates();

	// the viewport the meshes are drawn with, as TG_Shape sets it
	const vec4 savedViewport = gos_GetRenderViewport();
	const vec4 vp(TG_Shape::viewAddX, TG_Shape::viewAddY, TG_Shape::viewMulX, TG_Shape::viewMulY);
	gos_SetRenderViewport(vp.x, vp.y, vp.z, vp.w);

	// the world's lights, as the buildings and mechs are given them
	TG_HWLightsData lights;
	GatherLightsParameters(&lights, std::span<TG_Light* const>(eye->getWorldLights(), static_cast<size_t>(eye->getNumLights())));
	// but not the sun's colour: each unit and building sets that to the light
	// where it stands and leaves it, so the cover flashed with whichever
	// updated last. The sun as a unit on level ground gets it (terrainLight);
	// below the horizon the getters give the ambient alone.
	const float levelGround = eye->lightDirection.z;
	lights.lightColor[HW_LIGHT_SUN][0] = eye->getLightRed(levelGround) / 255.0f;
	lights.lightColor[HW_LIGHT_SUN][1] = eye->getLightGreen(levelGround) / 255.0f;
	lights.lightColor[HW_LIGHT_SUN][2] = eye->getLightBlue(levelGround) / 255.0f;
	const mat4 wvp = gos2my(TG_Shape::s_worldToClip);
	const float focusParam[4] = { focus.x, focus.y, focus.z, 0.0f };

	gos_SetRenderMaterialParameterMat4(mat, "wvp_", wvp);
	gos_SetRenderMaterialParameterMat4(mat, "projection_", gos_GetProjection());
	gos_SetRenderMaterialParameterFloat4(mat, "vp", vp);
	gos_SetRenderMaterialParameterFloat4(mat, "cover_focus_", focusParam);
	gos_SetRenderMaterialParameterFloat4(mat, "light_sun_color_", lights.lightColor[HW_LIGHT_SUN]);
	gos_SetRenderMaterialParameterFloat4(mat, "light_sun_dir_", lights.sunDir);
	gos_SetRenderMaterialParameterFloat4(mat, "light_ambient_", lights.lightColor[HW_LIGHT_AMBIENT]);
	gos_SetRenderMaterialUniformBlockBindingPoint(mat, "SceneData", SCENE_DATA_ATTACHMENT_SLOT);
	gos_ApplyRenderMaterial(mat);

	for (int model = 0; model < MODELS; ++model)
		if (c.count[model])
			gos_RenderIndexedArrayInstanced(g_gpu.ib[model], g_gpu.vb, g_gpu.vdecl, g_gpu.instances, g_gpu.idecl,
											c.start[model] * static_cast<uint32_t>(sizeof(Instance)), c.count[model]);
	gos_EndIndexedArrayBatch();

	gos_SetRenderViewport(savedViewport.x, savedViewport.y, savedViewport.z, savedViewport.w);
	gos_SetRenderState(gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
}

void shutdown ()
{
	g_cache = Cache();
	g_gpu.destroy();
}

} // namespace ground_cover
