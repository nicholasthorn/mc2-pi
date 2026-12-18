// groundcover.cpp -- PROTOTYPE of render-only ground cover (GROUND-DETAIL.md,
// layer a): stones from pebbles to boulders, grass tufts and bushes near the
// camera, placed by ground_scatter.h from map position. Built and projected
// on the CPU each frame, as the 2001 terrain is, only to judge the look; the
// spec's real design is instanced meshes on the GPU. MC2_GROUND_DETAIL bit 8.
// Reads the map, never writes it, and uses no shared random numbers, so the
// game state (and -deterministic's checksum) is untouched.

#include "terrain.h"
#include "camera.h"
#include "move.h"
#include "ground_scatter.h"
#include "Gates/gate.h"
#include <gameos.hpp>

#include <cmath>
#include <cstdio>
#include <vector>

extern float worldUnitsPerMeter;
extern CameraPtr eye;
extern MissionMapPtr GameMap;

namespace {

using ground_scatter::Ground;
using ground_scatter::Item;
using ground_scatter::Kind;

Ground groundAt (const glm::vec3& p)
{
	// the movement map's terrain type of the cell (MC_*_TYPE, dmapdata.h)
	if (!GameMap || !GameMap->map)
		return Ground::None;
	int r = 0, c = 0;
	land->worldToCell(p, r, c);
	if (r < 0 || c < 0 || r >= GameMap->height || c >= GameMap->width)
		return Ground::None;
	switch (GameMap->getTerrain(r, c))
	{
		case MC_GRASS_TYPE: case MC_MOSS_TYPE: case MC_FORESTFLOOR_TYPE:
		case MC_TUNDRA_TYPE: case MC_MUD_TYPE:
			return Ground::Soft;
		case MC_DIRT_TYPE: case MC_ASH_TYPE:
			return Ground::Hard;
		case MC_MOUNTAIN_TYPE: case MC_CLIFF_TYPE:
			return Ground::Rocky;
		default:	// water, concrete and cement, slime, none
			return Ground::None;
	}
}

// Kept off roads, water, buildings, walls and anything a unit cannot cross
bool cellFree (const glm::vec3& p)
{
	if (!GameMap || !GameMap->map)
		return true;
	int r = 0, c = 0;
	land->worldToCell(p, r, c);
	if (r < 0 || c < 0 || r >= GameMap->height || c >= GameMap->width)
		return false;
	return GameMap->getPassable(r, c) && !GameMap->getRoad(r, c) &&
		   land->getWater(p) == 0;
}

// Unit icosahedron
const float ICO_T = 1.618034f;
const glm::vec3 ICO_V[12] = {
	{-1, ICO_T, 0}, {1, ICO_T, 0}, {-1, -ICO_T, 0}, {1, -ICO_T, 0},
	{0, -1, ICO_T}, {0, 1, ICO_T}, {0, -1, -ICO_T}, {0, 1, -ICO_T},
	{ICO_T, 0, -1}, {ICO_T, 0, 1}, {-ICO_T, 0, -1}, {-ICO_T, 0, 1}};
const int ICO_F[20][3] = {
	{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
	{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};

struct Builder
{
	std::vector<gos_VERTEX> verts;
	glm::vec3 light;

	DWORD shade (const glm::vec3& base, const glm::vec3& n, float contact) const
	{
		const float lit = (0.42f + 0.7f * std::max(glm::dot(n, light), 0.0f)) * contact;
		const glm::vec3 c = glm::clamp(base * lit, 0.0f, 1.0f);
		// the vertex colour reaches the shader as B, G, R, A bytes here
		return 0xff000000u | (DWORD(c.b * 255.0f) << 16) | (DWORD(c.g * 255.0f) << 8) | DWORD(c.r * 255.0f);
	}

	// one triangle, world space; false if a corner is behind the camera
	bool tri (const glm::vec3 w[3], const glm::vec3& base, const float contact[3])
	{
		glm::vec3 n = glm::cross(w[1] - w[0], w[2] - w[0]);
		const float len = glm::length(n);
		if (len < 1e-6f)
			return true;
		n = n * (1.0f / len);
		if (n.z < 0.0f)		// two-sided: light the side facing up
			n = -n;
		gos_VERTEX g[3];
		for (int i = 0; i < 3; ++i)
		{
			Stuff::Vector4D s;
			eye->projectZ(w[i], s);
			if (s.w <= 0.0f || s.z <= 0.0f || s.z >= 1.0f)
				return false;
			g[i].x = s.x; g[i].y = s.y; g[i].z = s.z; g[i].rhw = s.w;
			g[i].u = g[i].v = 0.0f;
			g[i].argb = shade(base, n, contact[i]);
			g[i].frgb = 0xff000000u;
		}
		verts.insert(verts.end(), g, g + 3);
		return true;
	}

	void stone (const Item& it, const glm::vec3& at, float scale, const glm::vec3& base, float flat)
	{
		const float r = 0.5f * it.size * worldUnitsPerMeter * scale;
		const float c = std::cos(it.yaw), s = std::sin(it.yaw);
		glm::vec3 p[12];
		uint32_t h = ground_scatter::hash32(uint32_t(it.shape * 1e6f));
		for (int i = 0; i < 12; ++i)
		{
			const float j = 0.7f + 0.55f * ground_scatter::roll(h);
			glm::vec3 v = glm::normalize(ICO_V[i]) * j;
			v.z *= flat;
			p[i] = at + glm::vec3(c * v.x - s * v.y, s * v.x + c * v.y, v.z - 0.25f * flat) * r;
		}
		for (const auto& f : ICO_F)
		{
			const glm::vec3 w[3] = { p[f[0]], p[f[1]], p[f[2]] };
			float contact[3];
			for (int i = 0; i < 3; ++i)	// darker where it meets the ground
				contact[i] = 0.55f + 0.45f * glm::clamp((w[i].z - at.z) / (r * flat) + 0.3f, 0.0f, 1.0f);
			if (!tri(w, base, contact))
				return;
		}
	}

	void tuft (const Item& it, const glm::vec3& at, float scale, const glm::vec3& base)
	{
		const float hgt = it.size * worldUnitsPerMeter * scale;
		uint32_t h = ground_scatter::hash32(uint32_t(it.shape * 1e6f) + 7u);
		for (int b = 0; b < 6; ++b)
		{
			const float a = it.yaw + b * 1.047f + ground_scatter::roll(h);
			const float lean = 0.25f + 0.35f * ground_scatter::roll(h);
			const float wdt = 0.05f * worldUnitsPerMeter * scale;
			const glm::vec3 dir(std::cos(a), std::sin(a), 0.0f);
			const glm::vec3 side(-dir.y, dir.x, 0.0f);
			const glm::vec3 root = at + dir * (0.08f * hgt);
			const glm::vec3 w[3] = { root - side * wdt, root + side * wdt,
									 root + dir * (lean * hgt) + glm::vec3(0, 0, hgt * (0.7f + 0.3f * ground_scatter::roll(h))) };
			const float contact[3] = { 0.6f, 0.6f, 1.15f };
			if (!tri(w, base, contact))
				return;
		}
	}
};

uint32_t mapSeed (void)
{
	// the map's size: the same on every machine, different between maps
	return ground_scatter::hash32(uint32_t(Terrain::worldUnitsMapSide) * 2654435761u);
}

} // namespace

void groundCoverRender (void)
{
	static const int bits = mc2::gate::get<"MC2_GROUND_DETAIL">();
	if (!(bits & 8) || !eye || !land)
		return;

	// the ground point the camera looks at
	const glm::vec3 cam = eye->getPosition();
	glm::vec3 look = eye->getLookVector();
	glm::vec3 focus = cam;
	if (look.z < -0.05f)
	{
		const float t = (land->getTerrainElevation(cam) - cam.z) / look.z;
		focus = cam + look * t;
	}

	Builder b;
	b.light = glm::length(eye->lightDirection) > 1e-3f ? glm::normalize(eye->lightDirection) : glm::vec3(0.5f, 0.5f, 0.7f);

	const float m = worldUnitsPerMeter;
	const float cell = 3.0f * m;			// 3 m cells
	// how far each kind is drawn, metres (the far end shrinks it to nothing)
	const float reach[] = { 60.0f, 160.0f, 300.0f, 90.0f, 250.0f };
	const float maxReach = 300.0f * m;
	const uint32_t seed = mapSeed();
	const float x0 = Terrain::mapTopLeft3d.x, y0 = Terrain::mapTopLeft3d.y;

	const int c0 = int(std::floor((focus.x - maxReach - x0) / cell));
	const int c1 = int(std::floor((focus.x + maxReach - x0) / cell));
	const int r0 = int(std::floor((focus.y - maxReach - y0) / cell));
	const int r1 = int(std::floor((focus.y + maxReach - y0) / cell));
	const float mapSide = Terrain::worldUnitsMapSide;

	for (int cy = r0; cy <= r1; ++cy)
	{
		for (int cx = c0; cx <= c1; ++cx)
		{
			const float ex = x0 + cx * cell, ey = y0 + cy * cell;
			if (ex < x0 || ex + cell > x0 + mapSide || ey > y0 || ey + cell < y0 - mapSide)
				continue;
			const float dx = ex + 0.5f * cell - focus.x, dy = ey + 0.5f * cell - focus.y;
			const float d = std::sqrt(dx * dx + dy * dy);
			if (d > maxReach)
				continue;
			const glm::vec3 mid(ex + 0.5f * cell, ey + 0.5f * cell, 0.0f);
			const Ground g = groundAt(mid);
			if (g == Ground::None)
				continue;
			ground_scatter::itemsInCell(cx, cy, ex, ey, cell, g, 1.0f, seed, [&](const Item& it)
			{
				const float idx = std::sqrt((it.x - focus.x) * (it.x - focus.x) + (it.y - focus.y) * (it.y - focus.y));
				const float r = reach[int(it.kind)] * m;
				if (idx > r)
					return;
				const float scale = 1.0f - glm::smoothstep(0.7f * r, r, idx);
				glm::vec3 at(it.x, it.y, 0.0f);
				if (!cellFree(at))
					return;
				at.z = land->getTerrainElevation(at);
				const float t = it.tint - 0.5f;
				switch (it.kind)
				{
					case Kind::Pebble:
					case Kind::Rock:
					case Kind::Boulder:
					{
						const glm::vec3 stoneCol = (g == Ground::Rocky)
							? glm::vec3(0.50f, 0.47f, 0.43f) : glm::vec3(0.46f, 0.42f, 0.36f);
						b.stone(it, at, scale, stoneCol * (1.0f + 0.35f * t), it.kind == Kind::Boulder ? 0.6f : 0.45f);
						break;
					}
					case Kind::Tuft:
						b.tuft(it, at, scale, glm::vec3(0.36f + 0.15f * t, 0.42f + 0.08f * t, 0.16f));
						break;
					case Kind::Bush:
						b.stone(it, at, scale, glm::vec3(0.30f + 0.06f * t, 0.33f + 0.05f * t, 0.16f), 0.6f);
						break;
					default:
						break;
				}
			});
		}
	}

	static int frames = 0;
	if ((frames++ % 300) == 0)
		fprintf(stderr, "[GROUNDCOVER] focus %.0f, %.0f: %zu triangles\n", focus.x, focus.y, b.verts.size() / 3);
	if (b.verts.empty())
		return;

	static std::vector<WORD> index;
	const DWORD BATCH = 9999;	// the renderer's dynamic mesh holds 10240 vertices
	if (index.empty())
	{
		index.resize(BATCH);
		for (DWORD i = 0; i < BATCH; ++i)
			index[i] = WORD(i);
	}

	gos_SetRenderState(gos_State_Texture, 0);
	gos_SetRenderState(gos_State_AlphaMode, gos_Alpha_OneZero);
	gos_SetRenderState(gos_State_ZCompare, 1);
	gos_SetRenderState(gos_State_ZWrite, 1);
	gos_SetRenderState(gos_State_Culling, gos_Cull_None);
	gos_SetRenderState(gos_State_ShadeMode, gos_ShadeGouraud);
	for (size_t done = 0; done < b.verts.size(); done += BATCH)
	{
		const DWORD n = DWORD(std::min<size_t>(BATCH, b.verts.size() - done));
		gos_RenderIndexedArray(b.verts.data() + done, n, index.data(), n);
	}
	gos_SetRenderState(gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
}
