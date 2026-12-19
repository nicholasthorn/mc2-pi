// Render-only models from mods: .glb files named in data/model_overrides/
// models.json, built into the engine's shapes (model_override_shape.h,
// planning/future-features/KTX2-GLTF.md).

#include "model_override_shape.h"

#include "cident.h"
#include "cooked_texture.h"
#include "file.h"
#include "gltf_mesh.h"
#include "model_overrides.h"
#include "msl.h"
#include "txmmgr.h"

#include "gos_mods.h"
#include <utils/mc2log.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <optional>
#include <vector>

namespace {

// A shape's vertex buffer has three vertices a triangle and 16-bit indices
// (TG_TypeShape::CreateGPUBuffers): longer primitives become several shapes.
constexpr size_t kShapeTriangles = 65535 / 3;

// No mod's model is near this; a bigger file is turned down unread.
constexpr unsigned long kMaxModelFile = 32ul << 20;

// Every mod's models.json, lowest layer first, read once: mods are chosen
// when the game starts.
const std::vector<model_overrides::Record>& records (void)
{
	static const std::vector<model_overrides::Record> all = [] {
		std::vector<model_overrides::Record> out;
		for (const auto& [mod, text] : gos_ModLayerTexts("data/model_overrides/models.json"))
		{
			std::vector<std::string> notes;
			const std::string dir = (std::filesystem::path("mods") / mod / "data" / "model_overrides").generic_string();
			model_overrides::parse(text, dir, out, notes);
			for (const std::string& note : notes)
				MC2_LOG(Assets, Warn, "[MODEL] mods/{}/data/model_overrides/models.json: {}", mod, note);
		}
		return out;
	}();
	return all;
}

std::optional<std::vector<uint8_t>> readFile (std::string_view path)
{
	File file;
	if (file.open(std::string(path).c_str()) != NO_ERR)
		return std::nullopt;
	const unsigned long size = file.fileSize();
	if (size == 0 || size > kMaxModelFile)
		return std::nullopt;
	std::vector<uint8_t> bytes(size);
	if (file.read(bytes.data(), static_cast<long>(size)) != static_cast<long>(size))
		return std::nullopt;
	return bytes;
}

// The folder a path is in, with its '/'
std::string_view folderOf (std::string_view path)
{
	const size_t slash = path.rfind('/');
	return slash == std::string_view::npos ? std::string_view() : path.substr(0, slash + 1);
}

// The file of a model's texture: beside the model (in dir) first, then where
// the game keeps object textures (objectTextureName)
std::optional<std::string> texturePath (std::string_view dir, std::string_view txmName)
{
	const std::string name(txmName);
	FullPathFileName textureName;
	textureName.init(std::string(dir).c_str(), name.c_str(), "");
	if (textureFileExists(std::string_view(textureName)) || objectTextureName(textureName, name.c_str()))
		return std::string(textureName);
	return std::nullopt;
}

}

//-------------------------------------------------------------------------------
// The shape of a model read by gltf::readGlb: one TG_TypeShape for every
// primitive (or every kShapeTriangles of one), its vertices already where
// the model puts them, so every node centre is the origin.
bool TG_TypeMultiShape::LoadFromGltf (const gltf::Mesh& mesh)
{
	numTextures = static_cast<int>(mesh.textures.size());
	if (numTextures)
	{
		listOfTextures = static_cast<TG_TexturePtr>(malloc(sizeof(TG_Texture) * numTextures));
		memset(listOfTextures, 0, sizeof(TG_Texture) * numTextures);
		for (int i = 0; i < numTextures; i++)
		{
			// "NULLTXM" is an ASE model's untextured material
			const char* name = mesh.textures[i].empty() ? "NULLTXM" : mesh.textures[i].c_str();
			strncpy(listOfTextures[i].textureName, name, sizeof(listOfTextures[i].textureName) - 1);
			listOfTextures[i].mcTextureNodeIndex = 0xffffffff;
			listOfTextures[i].gosTextureHandle = 0xffffffff;
		}
	}

	for (const gltf::Primitive& p : mesh.primitives)
		numTG_TypeShapes += static_cast<int>((p.indices.size() / 3 + kShapeTriangles - 1) / kShapeTriangles);
	if (!numTG_TypeShapes)
		return false;
	listOfTypeShapes = static_cast<TG_TypeNodePtr*>(malloc(sizeof(TG_TypeNodePtr) * numTG_TypeShapes));
	memset(listOfTypeShapes, 0, sizeof(TG_TypeNodePtr) * numTG_TypeShapes);

	int next = 0;
	for (const gltf::Primitive& p : mesh.primitives)
	{
		const size_t triangles = p.indices.size() / 3;
		for (size_t first = 0; first < triangles; first += kShapeTriangles)
		{
			const size_t count = std::min(kShapeTriangles, triangles - first);
			TG_TypeShape* shape = new TG_TypeShape;
			shape->init();
			shape->CreateListOfTextures(listOfTextures, numTextures);
			listOfTypeShapes[next] = shape;
			snprintf(shape->nodeId, TG_NODE_ID, "gltf%d", next);
			strcpy(shape->parentId, "None");
			next++;

			// the vertices this part uses, numbered from 0
			std::vector<uint32_t> number(p.vertices.size(), UINT32_MAX);
			std::vector<uint32_t> used;
			for (size_t i = first * 3; i < (first + count) * 3; i++)
			{
				if (number[p.indices[i]] == UINT32_MAX)
				{
					number[p.indices[i]] = static_cast<uint32_t>(used.size());
					used.push_back(p.indices[i]);
				}
			}

			shape->numTypeVertices = DWORD(used.size());
			shape->listOfTypeVertices = static_cast<TG_TypeVertexPtr>(malloc(sizeof(TG_TypeVertex) * used.size()));
			for (size_t v = 0; v < used.size(); v++)
			{
				const gltf::Vertex& src = p.vertices[used[v]];
				TG_TypeVertex& dst = shape->listOfTypeVertices[v];
				dst.position = glm::vec3(src.position[0], src.position[1], src.position[2]);
				dst.normal = glm::vec3(src.normal[0], src.normal[1], src.normal[2]);
				dst.aRGBLight = src.argb;
				minBox = glm::min(minBox, dst.position);
				maxBox = glm::max(maxBox, dst.position);
			}

			shape->numTypeTriangles = DWORD(count);
			shape->listOfTypeTriangles = static_cast<TG_TypeTrianglePtr>(malloc(sizeof(TG_TypeTriangle) * count));
			memset(static_cast<void*>(shape->listOfTypeTriangles), 0, sizeof(TG_TypeTriangle) * count);
			for (size_t t = 0; t < count; t++)
			{
				TG_TypeTriangle& tri = shape->listOfTypeTriangles[t];
				const uint32_t* index = &p.indices[(first + t) * 3];
				const gltf::Vertex* corner[3] = { &p.vertices[index[0]], &p.vertices[index[1]], &p.vertices[index[2]] };
				for (int k = 0; k < 3; k++)
					tri.Vertices[k] = number[index[k]];
				tri.localTextureHandle = p.texture;
				tri.uvdata.u0 = corner[0]->uv[0];
				tri.uvdata.v0 = corner[0]->uv[1];
				tri.uvdata.u1 = corner[1]->uv[0];
				tri.uvdata.v1 = corner[1]->uv[1];
				tri.uvdata.u2 = corner[2]->uv[0];
				tri.uvdata.v2 = corner[2]->uv[1];
				// lighting uses the face normal (TG_Shape::MultiTransformShape):
				// the vertex normals' mean, so it agrees with them whatever
				// way the face is wound
				glm::vec3 n(0.0f);
				for (int k = 0; k < 3; k++)
					n += glm::vec3(corner[k]->normal[0], corner[k]->normal[1], corner[k]->normal[2]);
				const float length = glm::length(n);
				tri.faceNormal = length > 1e-6f ? n * (1.0f / length) : glm::vec3(0.0f, 1.0f, 0.0f);
			}
			shape->CreateVertexDeclaration();
			shape->CreateGPUBuffers();
		}
	}

	extentRadius = std::max(glm::length(minBox), glm::length(maxBox));
	return true;
}

//-------------------------------------------------------------------------------
// LoadFromGltf's input, from a loaded shape: each corner its own vertex, and
// each node's vertices moved back by its centre (movePosRelativeCenterNode).
void TG_TypeMultiShape::ExportMesh (gltf::Mesh& mesh) const
{
	mesh = gltf::Mesh();
	for (int i = 0; i < numTextures; i++)
		mesh.textures.emplace_back(listOfTextures[i].textureName);
	mesh.primitives.resize(std::max(numTextures, 1));
	for (size_t i = 0; i < mesh.primitives.size(); i++)
		mesh.primitives[i].texture = static_cast<uint32_t>(i);

	for (int n = 0; n < numTG_TypeShapes; n++)
	{
		if (!listOfTypeShapes[n] || listOfTypeShapes[n]->GetNodeType() != SHAPE_NODE)
			continue;
		const TG_TypeShape* shape = static_cast<const TG_TypeShape*>(listOfTypeShapes[n]);
		const glm::vec3 centre = listOfTypeShapes[n]->GetNodeCenter();
		for (DWORD t = 0; t < shape->numTypeTriangles; t++)
		{
			const TG_TypeTriangle& tri = shape->listOfTypeTriangles[t];
			const size_t p = tri.localTextureHandle < mesh.primitives.size() ? tri.localTextureHandle : 0;
			gltf::Primitive& prim = mesh.primitives[p];
			const float uv[3][2] = { { tri.uvdata.u0, tri.uvdata.v0 }, { tri.uvdata.u1, tri.uvdata.v1 }, { tri.uvdata.u2, tri.uvdata.v2 } };
			for (int k = 0; k < 3; k++)
			{
				if (tri.Vertices[k] >= shape->numTypeVertices)
					break;
				const TG_TypeVertex& v = shape->listOfTypeVertices[tri.Vertices[k]];
				gltf::Vertex out;
				const glm::vec3 at = v.position + centre;
				out.position = { at.x, at.y, at.z };
				out.normal = { v.normal.x, v.normal.y, v.normal.z };
				out.uv = { uv[k][0], uv[k][1] };
				out.argb = v.aRGBLight;
				prim.vertices.push_back(out);
			}
			// a triangle with a bad index is left out whole
			const size_t corners = prim.vertices.size() - prim.indices.size();
			if (corners != 3)
			{
				prim.vertices.resize(prim.indices.size());
				continue;
			}
			for (int k = 0; k < 3; k++)
				prim.indices.push_back(static_cast<uint32_t>(prim.indices.size()));
			mesh.triangles++;
		}
	}
}

//-------------------------------------------------------------------------------
// For a model drawn in another's place: its fog, highlight, lights and fade
// settings, as the appearance last set them on the other. The
// model's parts are not the other's, so each takes the other's first node's:
// a stock shape that sets these per node is followed as a whole.
void TG_MultiShape::CopyDrawState (const TG_MultiShape& from)
{
	if (!from.numTG_Shapes)
		return;
	const TG_Shape* src = from.listOfShapes[0].node;
	for (int i = 0; i < numTG_Shapes; i++)
	{
		TG_Shape* dst = listOfShapes[i].node;
		dst->aRGBHighlight = src->aRGBHighlight;
		dst->fogRGB = src->fogRGB;
		dst->shapeScalar = src->shapeScalar;
		dst->lightsOut = src->lightsOut;
		dst->recalcShadows = src->recalcShadows;
	}
	isHudElement = from.isHudElement;
	alphaValue = from.alphaValue;
	isClamped = from.isClamped;
	isMarker = from.isMarker;
}

//-------------------------------------------------------------------------------
// The record a mod gives a building's or a tree's stock shape, if any. A
// building drawn with a tree's shape (some mods' pines) takes a tree record.
static std::optional<model_overrides::Record> recordFor (std::string_view shapeName, bool isTree)
{
	if (shapeName.empty() || records().empty())
		return std::nullopt;
	std::optional<model_overrides::Record> record = model_overrides::find(records(), isTree ? "tree" : "staticprop", shapeName);
	if (!record && !isTree)
		record = model_overrides::find(records(), "tree", shapeName);
	return record;
}

//-------------------------------------------------------------------------------
void ModelOverrideShapes::load (std::string_view shapeName, bool isTree)
{
	destroy();
	const std::optional<model_overrides::Record> record = recordFor(shapeName, isTree);
	if (!record)
		return;

	const gltf::UpAxis axis = record->upAxisY ? gltf::UpAxis::y : gltf::UpAxis::legacy;
	auto read = [&](std::string_view path, ModelOverride& into) {
		const std::optional<std::vector<uint8_t>> bytes = readFile(path);
		std::string error;
		if (!bytes)
			error = "cannot be read";
		else if (const std::optional<gltf::Mesh> mesh = gltf::readGlb(*bytes, axis, error))
		{
			into.shape = new TG_TypeMultiShape;
			if (into.shape->LoadFromGltf(*mesh))
			{
				if (isTree)
				{
					// as the stock trees (TreeAppearanceType::init)
					into.shape->SetAlphaTest(true);
					into.shape->SetFilter(true);
				}
				// Loaded here, at mission load, for every instance: the handles
				// are the type's (TG_TypeMultiShape::SetTextureHandle), and
				// the types go before the textures are flushed (Mission::destroy).
				for (int i = 0; i < into.shape->GetNumTextures(); i++)
				{
					DWORD handle = 0xffffffff;
					char txmName[256];
					if (into.shape->GetTextureName(i, txmName, sizeof(txmName)) == 0 && strcmp(txmName, "NULLTXM") != 0)
					{
						if (const std::optional<std::string> file = texturePath(folderOf(path), txmName))
						{
							const bool alpha = S_strnicmp(txmName, "a_", 2) == 0;
							handle = mcTextureManager->loadTexture(file->c_str(), alpha ? gos_Texture_Alpha : gos_Texture_Solid,
								gosHint_DisableMipmap | gosHint_DontShrink);
							into.shape->SetTextureAlpha(i, alpha);
						}
						else
							MC2_LOG(Assets, Warn, "[MODEL] {}: texture {} is neither beside it nor with the game's; drawn untextured",
								path, txmName);
					}
					into.shape->SetTextureHandle(i, handle);
				}
				return true;
			}
			delete into.shape;
			into.shape = nullptr;
			error = "has no triangles";
		}
		MC2_LOG(Assets, Warn, "[MODEL] {} '{}': {} {}; the stock one is drawn", record->cls, shapeName, path, error);
		return false;
	};

	if (!read(record->source, intact))
		return;
	if (!record->destroyed.empty())
		read(record->destroyed, wreck);
	MC2_LOG(Assets, Info, "[MODEL] {} '{}': drawn as {}{}", record->cls, shapeName, record->source,
		wreck.shape ? ", destroyed as " + record->destroyed : std::string(", the stock wreck once destroyed"));
}

//-------------------------------------------------------------------------------
void ModelOverrideShapes::refuse (std::string_view shapeName, std::string_view why)
{
	if (const std::optional<model_overrides::Record> record = recordFor(shapeName, false))
		MC2_LOG(Assets, Warn, "[MODEL] {} '{}': {} not used, as {}; the stock model is drawn", record->cls, shapeName,
			record->source, why);
}

//-------------------------------------------------------------------------------
void ModelOverrideShapes::setLightRGBs (uint32_t hotPink, uint32_t hotGreen, uint32_t hotYellow)
{
	for (ModelOverride* model : { &intact, &wreck })
		if (model->shape)
			model->shape->SetLightRGBs(hotPink, hotGreen, hotYellow);
}

//-------------------------------------------------------------------------------
TG_MultiShape* ModelOverride::create (void) const
{
	if (!shape)
		return nullptr;
	TG_MultiShape* instance = shape->CreateFrom();
	instance->SetUseShadow(true);		// a model casts its own shadow
	return instance;
}

//-------------------------------------------------------------------------------
void ModelOverrideShapes::attach (TG_TypeMultiShape* const* intactTypes, int count, TG_TypeMultiShape* stockWreck) const
{
	if (!intact.present())
		return;
	for (int i = 0; i < count; i++)
	{
		if (intactTypes[i])
		{
			intactTypes[i]->drawnAs = &intact;
			intactTypes[i]->drawnAsWrecked = (!stockWreck && wreck.present()) ? &wreck : nullptr;
		}
	}
	if (stockWreck)
		stockWreck->drawnAs = wreck.present() ? &wreck : nullptr;
}

//-------------------------------------------------------------------------------
// The mod's model this instance draws in its place, if any (drawnAs).
const ModelOverride* TG_MultiShape::WantedModel (void) const
{
	if (!myMultiType)
		return nullptr;
	return (wrecked && myMultiType->drawnAsWrecked) ? myMultiType->drawnAsWrecked : myMultiType->drawnAs;
}


//-------------------------------------------------------------------------------
// The instance of that model, made the first time it is wanted and again when
// another is (a wreck), with this shape's draw state; it casts the shadow,
// in place of any shadow shape too.
TG_MultiShape* TG_MultiShape::FollowModel (void)
{
	const ModelOverride* want = WantedModel();
	if (want != drawnFrom)
	{
		delete drawnModel;
		drawnModel = want ? want->create() : nullptr;
		drawnFrom = want;
	}
	if (drawnModel)
		drawnModel->CopyDrawState(*this);
	return drawnModel;
}

//-------------------------------------------------------------------------------
void ModelOverrideShapes::destroy (void)
{
	for (ModelOverride* model : { &intact, &wreck })
	{
		delete model->shape;
		model->shape = nullptr;
	}
}
