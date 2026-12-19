// code/missilemodels.cpp: see missilemodels.h.
#include "missilemodels.h"
#include "valleyfog.h"

#include "mclib.h"
#include "camera.h"
#include "cmponent.h"
#include "gltf_mesh.h"
#include "msl.h"
#include "txmmgr.h"
#include "timing.h"
#include "render_options.h"
#include <utils/mc2log.h>

#include <array>
#include <unordered_map>
#include <vector>

extern bool useFog;

namespace ms = mc2::missile_salvo;

namespace missile_models {
namespace {

constexpr int kLaunchers = static_cast<int>(ms::Launcher::Thunderbolt) + 1;
// at most this many puffs behind each rocket
constexpr int kMaxPuffs = 24;

// One launcher's rocket: the cut mesh, with its textures loaded.
struct Kind {
	TG_TypeMultiShape* type = nullptr;
	bool tried = false;
};
std::array<Kind, kLaunchers> kinds;

struct TrailPuff {
	ms::Puff puff;
	bool exhaust;		// a rocket's newest puff, drawn as its glow
};

struct Salvo {
	std::array<TG_MultiShape*, ms::kMaxRockets> shapes {};	// a launched rocket's, from its launch
	std::vector<TrailPuff> puffs;
	long frame = -1;		// the turn update() placed them in
};
std::unordered_map<const void*, Salvo> salvos;

// The stock rack's mesh, cut to one rocket, centred on it and scaled to a
// flying rocket's size; null if the mesh is missing or the cut is empty.
TG_TypeMultiShape* cutRocket (ms::Launcher launcher)
{
	const std::string name(ms::meshName(launcher));
	FullPathFileName aseName, tglName;
	aseName.init(tglPath, name.c_str(), ".ase");
	tglName.init(tglPath, name.c_str(), ".tgl");
	if (!fileExists(aseName) && !fileExists(tglName))
		return nullptr;

	TG_TypeMultiShape stock;
	stock.LoadTGMultiShapeFromASE(aseName);
	gltf::Mesh mesh;
	stock.ExportMesh(mesh);

	// every corner, three a triangle, in the order of the primitives
	std::vector<glm::vec3> corners;
	for (const gltf::Primitive& p : mesh.primitives)
		for (uint32_t index : p.indices)
			corners.emplace_back(p.vertices[index].position[0], p.vertices[index].position[1], p.vertices[index].position[2]);
	const std::vector<uint32_t> keep = ms::partTriangles(corners, ms::rocketParts(launcher));
	if (keep.empty())
		return nullptr;

	glm::vec3 lo(1e30f), hi(-1e30f);
	for (uint32_t t : keep)
		for (int k = 0; k < 3; k++)
		{
			lo = glm::min(lo, corners[t * 3 + k]);
			hi = glm::max(hi, corners[t * 3 + k]);
		}
	const glm::vec3 centre = (lo + hi) * 0.5f;
	const float scale = ms::rocketScale(launcher);

	gltf::Mesh rocket;
	rocket.textures = mesh.textures;
	rocket.primitives.resize(mesh.primitives.size());
	std::vector<bool> kept(corners.size() / 3, false);
	for (uint32_t t : keep)
		kept[t] = true;
	size_t first = 0;		// the primitive's first triangle among all of them
	for (size_t p = 0; p < mesh.primitives.size(); p++)
	{
		const gltf::Primitive& from = mesh.primitives[p];
		gltf::Primitive& to = rocket.primitives[p];
		to.texture = from.texture;
		const size_t count = from.indices.size() / 3;
		for (size_t t = 0; t < count; t++)
		{
			if (!kept[first + t])
				continue;
			for (int k = 0; k < 3; k++)
			{
				gltf::Vertex v = from.vertices[from.indices[t * 3 + k]];
				for (int a = 0; a < 3; a++)
					v.position[a] = (v.position[a] - centre[a]) * scale;
				to.indices.push_back(static_cast<uint32_t>(to.vertices.size()));
				to.vertices.push_back(v);
			}
			rocket.triangles++;
		}
		first += count;
	}

	TG_TypeMultiShape* type = new TG_TypeMultiShape;
	if (!type->LoadFromGltf(rocket))
	{
		delete type;
		return nullptr;
	}
	MC_TextureManager::ClassScope textureClass(gosHint_ClassMechs);	// for the filtering options
	for (long i = 0; i < type->GetNumTextures(); i++)
	{
		char txmName[256];
		type->GetTextureName(i, txmName, 256);
		FullPathFileName textureName;
		if (objectTextureName(textureName, txmName))
			type->SetTextureHandle(i, mcTextureManager->loadTexture(textureName, gos_Texture_Solid, gosHint_DisableMipmap | gosHint_DontShrink));
		else
			type->SetTextureHandle(i, 0xffffffff);
	}
	MC2_LOG(Assets, Info, "[MISSILE] {}: one rocket of {} triangles, of {}", name, rocket.triangles, mesh.triangles);
	return type;
}

TG_TypeMultiShape* rocketType (ms::Launcher launcher)
{
	Kind& kind = kinds[static_cast<size_t>(launcher)];
	if (!kind.tried)
	{
		kind.tried = true;
		kind.type = cutRocket(launcher);
		if (!kind.type)
			MC2_LOG(Assets, Warn, "[MISSILE] {}: no mesh, missiles keep the classic trail", ms::meshName(launcher));
	}
	return kind.type;
}

// The fog on a shape at this height, as GenericAppearance::update works it out
DWORD heightFogAt (const glm::vec3& position)
{
	if (!useFog)
		return 0xffffffff;
	const float fogStart = eye->fogStart;
	const float fogFull = eye->fogFull;
	if (position.z >= fogStart || fogStart <= fogFull)
		return 0xffu << 24;
	float fog = (fogStart - position.z) / (fogStart - fogFull);
	fog = fog <= 1.0f ? (1.0f - fog * fog) * 256.0f : 256.0f;
	return static_cast<DWORD>(std::min(255l, float2long(fog))) << 24;
}

// ... and the valley fog there
DWORD fogAt (const glm::vec3& position)
{
	return valleyfog::frgb(heightFogAt(position), position.x, position.y, position.z);
}

void freeShapes (Salvo& salvo)
{
	for (TG_MultiShape*& shape : salvo.shapes)
	{
		delete shape;
		shape = nullptr;
	}
}

void drawPuff (const ms::Puff& puff, bool glow)
{
	glm::vec3 centre = puff.position;
	Stuff::Vector4D screen, edge;
	if (!eye->projectZSigned(centre, screen) || screen.w <= 0.0f || screen.z < 0.0f || screen.z >= 1.0f)
		return;
	// the puff's size on screen: its radius, upward
	glm::vec3 top = puff.position + glm::vec3(0.0f, 0.0f, puff.radius);
	eye->projectZSigned(top, edge);
	const float r = std::max(1.0f, std::hypot(edge.x - screen.x, edge.y - screen.y));

	const DWORD alpha = static_cast<DWORD>(std::clamp(puff.alpha, 0.0f, 1.0f) * 255.0f) << 24;
	const DWORD rgb = glow ? 0x00ffc060 : 0x00a8a49c;
	gos_VERTEX corner[4];
	const float dx[4] = { -r, r, r, -r };
	const float dy[4] = { -r, -r, r, r };
	for (int k = 0; k < 4; k++)
	{
		corner[k].x = screen.x + dx[k];
		corner[k].y = screen.y + dy[k];
		corner[k].z = screen.z;
		corner[k].rhw = screen.w;
		corner[k].argb = alpha | rgb;
		corner[k].frgb = 0xff000000;
		corner[k].u = 0.0f;
		corner[k].v = 0.0f;
	}
	gos_VERTEX tri[3] = { corner[0], corner[1], corner[2] };
	mcTextureManager->addVertices(0xffffffff, tri, MC2_DRAWALPHA);
	tri[1] = corner[2];
	tri[2] = corner[3];
	mcTextureManager->addVertices(0xffffffff, tri, MC2_DRAWALPHA);
}

}  // namespace

bool appliesTo (long masterId, ms::Launcher& launcher, int& rockets)
{
	if (!mc2::render_options::current().missileModels)
		return false;
	if (masterId < 0 || masterId >= MasterComponent::numComponents || !MasterComponent::masterList)
		return false;
	const char* name = MasterComponent::masterList[masterId].getName();
	if (!name || !ms::launcherFor(name, launcher))
		return false;
	rockets = ms::rocketsFor(name);
	return rocketType(launcher) != nullptr;
}

void update (const void* bolt, ms::Launcher launcher, const ms::Flight& flight, float flightSeconds)
{
	TG_TypeMultiShape* type = rocketType(launcher);
	if (!type || !eye)
		return;
	Salvo& salvo = salvos[bolt];
	salvo.frame = turn;
	salvo.puffs.clear();

	const float s = ms::progress(flight);
	const int rockets = std::clamp(flight.rockets, 1, ms::kMaxRockets);
	const int trailLevel = mc2::render_options::current().missileTrail;
	const ms::TrailLook look = ms::trailLook(trailLevel);
	ms::Puff puffs[kMaxPuffs];
	for (int i = 0; i < rockets; i++)
	{
		const ms::Rocket r = ms::rocketAt(flight, i, s);
		if (!r.launched)
			continue;
		if (!salvo.shapes[i])
			salvo.shapes[i] = type->CreateFrom();

		TG_MultiShape* shape = salvo.shapes[i];
		shape->SetFogRGB(fogAt(r.position));
		shape->SetLightList(eye->getWorldLights(), eye->getNumLights());
		const glm::vec3 at(-r.position.x, r.position.z, r.position.y);
		shape->TransformMultiShape(at, ms::noseAlong(r.heading));

		const int n = ms::trailPuffs(flight, i, s, flightSeconds, look, puffs, kMaxPuffs);
		for (int k = 0; k < n; k++)
		{
			salvo.puffs.push_back({puffs[k], k == 0});
			mcTextureManager->addTriangle(0xffffffff, MC2_DRAWALPHA);
			mcTextureManager->addTriangle(0xffffffff, MC2_DRAWALPHA);
		}
	}
}

void render (const void* bolt)
{
	const auto it = salvos.find(bolt);
	if (it == salvos.end() || !eye)
		return;
	auto& [key, salvo] = *it;
	// drawn only in the frame update() counted them in
	if (salvo.frame != turn)
		return;
	for (TG_MultiShape* shape : salvo.shapes)
		if (shape)
			shape->Render();
	for (const TrailPuff& p : salvo.puffs)
		drawPuff(p.puff, p.exhaust);
}

void release (const void* bolt)
{
	const auto it = salvos.find(bolt);
	if (it == salvos.end())
		return;
	auto& [key, salvo] = *it;
	freeShapes(salvo);
	salvos.erase(it);
}

void releaseAll ()
{
	for (auto& [bolt, salvo] : salvos)
		freeShapes(salvo);
	salvos.clear();
	for (Kind& kind : kinds)
	{
		delete kind.type;
		kind = Kind();
	}
}

}  // namespace missile_models
