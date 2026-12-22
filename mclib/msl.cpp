//-------------------------------------------------------------------------------
//
// Multiple TG Shape Layer
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
// Replace MLR for a myriad number of reasons.
//
// Started 4/16/99
//
// FFS
//
//-------------------------------------------------------------------------------

//-------------------------------------------------------------------------------
// Include Files
#ifndef MSL_H
#include"msl.h"
#endif

#include"txmmgr.h"

#ifndef CIDENT_H
#include"cident.h"
#endif

#ifndef PATHS_H
#include"paths.h"
#endif

#ifndef MATHFUNC_H
#include"mathfunc.h"
#endif

#ifndef CAMERA_H
#include"camera.h"
#endif

#ifndef CELINE_H
#include"celine.h"
#endif

#ifndef DBASEGUI_H
#include"dbasegui.h"
#endif

#ifndef TIMING_H
#include"timing.h"
#endif

#include<toolos.hpp>
#include"msl_text.h"


#include "../ARM/Microsoft.Xna.Arm.h"
#include<utils/str_bounded.h>
#include"gos_mods.h"
#include"derived_file.h"
#include "math/mc2_xform.h"
#include "draw_replay.h"
#include "draw_replay_log.h"
#include "draw_blend.h"
#include "Gates/gate.h"
#include "mc2format.h"
#include <utils/mc2log.h>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
using namespace Microsoft::Xna::Arm;

//-------------------------------------------------------------------------------
extern void GetNumberData (char *rawData, char *result);
extern void GetNameData (char *rawData, char *result);
extern void GetWordData (char *rawData, char *result);

extern int ObjectTextureSize;

#define CURRENT_SHAPE_VERSION		0xBAFDECAF
#define CURRENT_ANIM_VERSION		0xBADDECAF

// sebi: defined in windows.h
#ifndef LINUX_BUILD
#define MAX_PATH					256
#endif

//-------------------------------------------------------------------------------
// A frame with no tick draws again what the last tick drew (draw_replay.h,
// SIM-TICK.md step 3a). A shape transform is recorded with the lighting it
// ran under: the light list, lights 0 and 1, which the actors set for each
// object (a tree also switches the sun off, TreeAppearance::update), and the
// haze factor, which recalcBounds sets. And with its textures: they are its
// type's, shared by every instance, and a mech or vehicle puts its own paint
// in them before it transforms (Mech3DAppearance::updateGeometry). A GPU mesh
// counts its draw under the texture it transforms with and is drawn under its
// own paint, so a replay with the last-drawn one's paint would leave every
// other instance of the type nowhere to go (MC_TextureManager::addRenderShape).
//
// So that no further object has to be found by eye: MC2_REPLAY_CHECK replays
// each tick at once and compares what every transform made (its texture
// counts and its lighting) with the tick's, and a shape transformed in the
// tick's update outside the record is logged ([REPLAY]).
namespace
{
	struct ReplayTexture
	{
		DWORD handle;
		bool alpha;
	};

	struct ReplayTransform
	{
		TG_MultiShape* shape = nullptr;
		// this tick's slice of drawReplayTextures
		DWORD firstTexture = 0;
		DWORD numTextures = 0;
		glm::vec3 pos{0.0f};
		glm::quat rot = mc2::math::quatXYZW(0.0f, 0.0f, 0.0f, 1.0f);
		TG_LightPtr* lights = nullptr;
		DWORD numLights = 0;
		float haze = 0.0f;
		DWORD lightRGB[2] = {0, 0};
		float lightIntensity[2] = {0.0f, 0.0f};
		bool lightActive[2] = {true, true};
		// MC2_REPLAY_CHECK: what the tick's transform made
		uint64_t countDigest = 0;
		uint64_t lightDigest = 0;
		// and the point lights it was lit by: one a later object moves in
		// the same tick lights the replay otherwise, which is no fault
		uint64_t pointLights = 0;
	};

	// Kept to the end of the process: the shapes of static arrays
	// (testShape in mechcmd2.cpp) are destroyed at exit, after this file's
	// statics, and their destroy() forgets them here
	template <typename T>
	union NeverDestroyed
	{
		T value;
		NeverDestroyed () : value() {}
		~NeverDestroyed () {}
	};

	NeverDestroyed<mc2::sim::DrawReplayLog<ReplayTransform>> drawReplayLogStore;
	auto& drawReplayLog = drawReplayLogStore.value;
	NeverDestroyed<std::vector<ReplayTexture>> drawReplayTexturesStore;
	auto& drawReplayTextures = drawReplayTexturesStore.value;

	// Drawing between ticks (draw_blend.h): each shape's pose on the tick
	// before the last, and the alpha to draw at (below 0: no blend)
	NeverDestroyed<std::unordered_map<const TG_MultiShape*, mc2::sim::BlendPose>> drawPrevPosesStore;
	auto& drawPrevPoses = drawPrevPosesStore.value;
	// and on the last tick, the next one's prev poses
	NeverDestroyed<std::unordered_map<const TG_MultiShape*, mc2::sim::BlendPose>> drawTickPosesStore;
	auto& drawTickPoses = drawTickPosesStore.value;
	float drawBlendAlpha = -1.0f;
	// the frame's ticks still to run, after a camera following a shape has
	// followed it
	int drawTicksDue = 0;

	// Where a shape is drawn this frame: the offset that takes its tick pose
	// to its blended one, and the blended place (for its shadow)
	struct DrawBlend
	{
		glm::mat4 offset;
		glm::mat4 offsetInverse;
		glm::mat4 drawOrigin;
		glm::vec3 pos;
		float yaw;
	};

	std::optional<DrawBlend> drawBlendFor (const TG_MultiShape* shape, const glm::vec3& pos, const glm::quat& rot)
	{
		if (drawBlendAlpha < 0.0f)
			return std::nullopt;
		const auto prev = drawPrevPoses.find(shape);
		if (prev == drawPrevPoses.end())
			return std::nullopt;
		const auto& [prevShape, prevPose] = *prev;
		const std::optional<mc2::sim::BlendPose> blended = mc2::sim::blendPose(prevPose, {pos, rot}, drawBlendAlpha);
		if (!blended)
			return std::nullopt;
		const mc2::sim::BlendPose& now = *blended;
		DrawBlend blend;
		const glm::mat4 tickOrigin = mc2::sim::poseMatrix({pos, rot});
		const glm::mat4 drawOrigin = mc2::sim::poseMatrix(now);
		// both are rigid, and so is the offset
		blend.offset = mc2::math::multiplyAffine(mc2::math::invertRigid(tickOrigin), drawOrigin);
		blend.offsetInverse = mc2::math::invertRigid(blend.offset);
		blend.drawOrigin = drawOrigin;
		blend.pos = now.pos;
		blend.yaw = mc2::math::eulerFromQuat(now.rot).yaw;
		return blend;
	}

	// a mod's model drawn in a shape's place is drawn where the shape is
	const DrawBlend* drawBlendOuter = nullptr;
	struct DrawBlendScope
	{
		const DrawBlend* was;
		explicit DrawBlendScope (const DrawBlend* blend) : was(drawBlendOuter) { drawBlendOuter = blend; }
		~DrawBlendScope () { drawBlendOuter = was; }
		DrawBlendScope (const DrawBlendScope&) = delete;
		DrawBlendScope& operator= (const DrawBlendScope&) = delete;
	};

	TG_LightPtr replayLight (std::span<TG_LightPtr> lights, DWORD index)
	{
		return (index < lights.size()) ? lights[index] : nullptr;
	}

	// a replay runs: its transforms are not the game's own
	bool drawReplaying = false;

	bool replayCheckOn (void)
	{
		static const bool on = mc2::gate::get<"MC2_REPLAY_CHECK">();
		return on;
	}

	// what the outermost transform running now has made (FNV-1a)
	struct ReplayDigest
	{
		uint64_t counts = 0;
		uint64_t lights = 0;
	};
	ReplayDigest drawDigest;

	void digestMix (uint64_t& h, const void* data, size_t size)
	{
		if (h == 0)
			h = 14695981039346656037ull;
		const unsigned char* p = static_cast<const unsigned char*>(data);
		for (size_t i = 0; i < size; i++)
			h = (h ^ p[i]) * 1099511628211ull;
	}

	// a word at a time: one per vertex
	void digestWord (uint64_t& h, uint64_t word)
	{
		if (h == 0)
			h = 14695981039346656037ull;
		h = (h ^ word) * 1099511628211ull;
	}

	// a shape named by its first texture (its file name is kept in debug
	// builds only)
	std::string shapeNameOf (const TG_MultiShape* shape)
	{
		TG_TypeMultiShape* type = shape ? const_cast<TG_MultiShape*>(shape)->GetMultiType() : nullptr;
		char name[64] = {};
		if (!type || (type->GetNumTextures() == 0) || (type->GetTextureName(0, name, sizeof(name)) != 0) || !name[0])
			return "a shape with no texture";
		return std::string("the shape with texture ") + name;
	}

	// says a thing once per shape type and kind of fault
	void sayOnce (std::string_view key, std::string_view line)
	{
		static NeverDestroyed<std::unordered_set<std::string>> saidStore;
		const auto [where, added] = saidStore.value.insert(std::string(key));
		if (added)
			MC2_LOG(Render, Warn, "{}", line);
	}

	// the point and spot lights (all but the sun and the ambient) a
	// transform is lit by, as they stand
	uint64_t pointLightsDigest (TG_LightPtr* lights, DWORD numLights)
	{
		uint64_t h = 0;
		for (DWORD i = 2; lights && (i < numLights); i++)
		{
			const TG_LightPtr l = lights[i];
			if (!l)
				continue;
			const float f[11] = {l->intensity, l->closeDistance, l->farDistance,
				l->direction.x, l->direction.y, l->direction.z,
				l->position.x, l->position.y, l->position.z, l->active ? 1.0f : 0.0f,
				static_cast<float>(l->lightType)};
			const DWORD rgb = l->GetaRGB();
			digestMix(h, f, sizeof(f));
			digestMix(h, &rgb, sizeof(rgb));
		}
		return h;
	}

	// a game step's sim part is running (Mission::updatePass): a shape
	// transformed there outside the record is drawn on ticks only
	bool simPartNow = false;
	// the last tick each such shape was seen on: once is no fault (a
	// building's wreck, made and transformed where it is destroyed, is in
	// the record from the next tick on); on two ticks it never is
	NeverDestroyed<std::unordered_map<const TG_MultiShape*, long>> outsideTurnStore;
	auto& outsideTurn = outsideTurnStore.value;

	void noteOutsideRecord (const TG_MultiShape* shape)
	{
		if (!simPartNow || !replayCheckOn())
			return;
		const auto [seen, first] = outsideTurn.try_emplace(shape, turn);
		auto& [seenShape, lastTurn] = *seen;
		if (first || (lastTurn == turn))
			return;
		lastTurn = turn;
		const std::string name = shapeNameOf(shape);
		sayOnce("outside:" + name, "[REPLAY] " + name + " is transformed in the tick's update outside the record, "
			"so frames with no tick do not draw it (Mission::updatePass)");
	}

	void drawReplaySync (void)
	{
		mc2::sim::drawReplayCounting = drawReplayLog.countsTriangles();
		mc2::sim::drawReplayDigesting = replayCheckOn() && drawReplayLog.inside();
	}

	void drawReplayNoteTransform (TG_MultiShape* shape, const glm::vec3& pos, const glm::quat& rot)
	{
		if (!drawReplayLog.countsTriangles())
		{
			if (!drawReplayLog.inside() && !drawReplaying)
				noteOutsideRecord(shape);
			return;
		}
		drawTickPoses[shape] = {pos, rot};
		ReplayTransform t;
		t.shape = shape;
		t.pos = pos;
		t.rot = rot;
		t.lights = TG_Shape::s_listOfLights;
		t.numLights = TG_Shape::s_numLights;
		t.haze = Camera::HazeFactor;
		if (replayCheckOn())
			t.pointLights = pointLightsDigest(t.lights, t.lights ? t.numLights : 0);
		TG_TypeMultiShapePtr type = shape->GetMultiType();
		t.firstTexture = static_cast<DWORD>(drawReplayTextures.size());
		t.numTextures = static_cast<DWORD>(type->GetNumTextures());
		for (DWORD j = 0; j < t.numTextures; j++)
			drawReplayTextures.push_back({type->GetTextureHandle(j), type->GetTextureAlpha(j)});
		for (DWORD i = 0; i < 2; i++)
		{
			if (TG_LightPtr light = replayLight({t.lights, t.lights ? t.numLights : 0}, i))
			{
				t.lightRGB[i] = light->GetaRGB();
				t.lightIntensity[i] = light->intensity;
				t.lightActive[i] = light->active;
			}
		}
		drawReplayLog.noteTransform(t);
	}

	void drawReplayForget (TG_MultiShape* shape)
	{
		drawPrevPoses.erase(shape);
		drawTickPoses.erase(shape);
		outsideTurn.erase(shape);
		drawReplayLog.forget([shape](const ReplayTransform& t) { return t.shape == shape; });
	}

	// MC2_REPLAY_CHECK: the outermost transform's fingerprint is made while
	// it runs (the texture manager's counts) and as it ends (each node's
	// lighting, TransformMultiShape's DrawReplayDigest); kept in its record
	// on a tick
	void drawReplayDigestEnd (void)
	{
		if (drawReplayLog.countsTriangles())
			drawReplayLog.amendLastTransform([](ReplayTransform& t)
			{
				t.countDigest = drawDigest.counts;
				t.lightDigest = drawDigest.lights;
			});
	}

	// what a transform counts or transforms inside it is its own
	struct DrawReplayInside
	{
		DrawReplayInside () { drawReplayLog.enter(); drawReplaySync(); }
		~DrawReplayInside () { drawReplayLog.leave(); drawReplaySync(); }
		DrawReplayInside (const DrawReplayInside&) = delete;
		DrawReplayInside& operator= (const DrawReplayInside&) = delete;
	};
}

bool mc2::sim::drawReplayCounting = false;
bool mc2::sim::drawReplayDigesting = false;

void mc2::sim::drawReplayDigestCount (uint32_t nodeId, uint32_t flags)
{
	const uint32_t v[2] = {nodeId, flags};
	digestMix(drawDigest.counts, v, sizeof(v));
}

void mc2::sim::drawReplaySimPart (bool on)
{
	simPartNow = on;
}

void mc2::sim::drawReplayNoteTriangle (uint32_t nodeId, uint32_t flags)
{
	drawReplayLog.noteTriangle(nodeId, flags);
}

void mc2::sim::drawReplayBegin (long turn)
{
	// the last tick's poses are what this one blends from
	drawPrevPoses.swap(drawTickPoses);
	drawTickPoses.clear();
	drawReplayTextures.clear();
	drawReplayLog.begin(turn);
	drawReplaySync();
}

void mc2::sim::drawReplayEnd (void)
{
	drawReplayLog.end();
	drawReplaySync();
}

void mc2::sim::drawReplayClear (void)
{
	drawPrevPoses.clear();
	drawTickPoses.clear();
	drawReplayTextures.clear();
	outsideTurn.clear();
	drawReplayLog.clear();
	drawReplaySync();
}

void mc2::sim::drawReplaySetAlpha (float alpha, int ticksDue)
{
	drawBlendAlpha = alpha;
	drawTicksDue = ticksDue;
}

glm::vec3 mc2::sim::drawFollowShift (const TG_MultiShape* shape)
{
	const auto prev = drawPrevPoses.find(shape);
	const auto cur = drawTickPoses.find(shape);
	if ((prev == drawPrevPoses.end()) || (cur == drawTickPoses.end()))
		return glm::vec3(0.0f);
	const auto& [prevShape, prevPose] = *prev;
	const auto& [curShape, curPose] = *cur;
	const float ahead = (drawBlendAlpha < 0.0f) ? drawBlendAlpha : (drawBlendAlpha + static_cast<float>(drawTicksDue));
	return mc2::sim::followShift(prevPose.pos, curPose.pos, ahead);
}

float mc2::sim::drawReplayAlpha (void)
{
	return drawBlendAlpha;
}

// check: MC2_REPLAY_CHECK, right after the tick: compares each transform's
// fingerprint with the tick's and adds no counts outside a transform
static bool replayRecord (long turn, bool check)
{
	if (!drawReplayLog.validFor(turn))
		return false;
	drawReplaying = true;

	// the frame's own lighting is put back afterwards
	TG_LightPtr* const frameLights = TG_Shape::s_listOfLights;
	const DWORD frameNumLights = TG_Shape::s_numLights;
	const float frameHaze = Camera::HazeFactor;
	struct SavedLight
	{
		TG_LightPtr light;
		DWORD rgb;
		float intensity;
		bool active;
	};
	// kept between frames, so a replay allocates nothing
	static std::vector<SavedLight> saved;
	saved.clear();

	drawReplayLog.replay(
		[&](const ReplayTransform& t)
		{
			// The actors light a shape by the camera's active lights or by
			// none. That list is the camera's now: it shrinks when a light
			// goes out (an explosion's, freed by Carnage::update), so the
			// tick's pointer and count could reach a freed light
			TG_LightPtr* const lights = (t.lights && eye) ? eye->getWorldLights() : nullptr;
			const DWORD numLights = lights ? eye->getNumLights() : 0;
			for (DWORD i = 0; i < 2; i++)
			{
				TG_LightPtr light = replayLight({lights, numLights}, i);
				if (!light)
					continue;
				if (std::none_of(saved.begin(), saved.end(), [light](const SavedLight& s) { return s.light == light; }))
					saved.push_back({light, light->GetaRGB(), light->intensity, light->active});
				light->SetaRGB(t.lightRGB[i]);
				light->intensity = t.lightIntensity[i];
				light->active = t.lightActive[i];
			}
			TG_Shape::s_listOfLights = lights;
			TG_Shape::s_numLights = numLights;
			Camera::HazeFactor = t.haze;
			TG_TypeMultiShapePtr type = t.shape->GetMultiType();
			for (DWORD j = 0; j < t.numTextures; j++)
			{
				const ReplayTexture& texture = drawReplayTextures[t.firstTexture + j];
				type->SetTextureHandle(j, texture.handle);
				type->SetTextureAlpha(j, texture.alpha);
			}
			// a point light a later object moved in the tick lights this
			// differently, and rightly: its lighting is not compared
			const bool sameLights = !check || (pointLightsDigest(lights, numLights) == t.pointLights);
			t.shape->TransformMultiShape(t.pos, t.rot);
			if (check)
			{
				const char* what = (drawDigest.counts != t.countDigest) ? "texture counts"
					: (sameLights && (drawDigest.lights != t.lightDigest)) ? "lighting" : nullptr;
				if (what)
				{
					const std::string name = shapeNameOf(t.shape);
					sayOnce(std::string("check:") + what + ":" + name, mc2::fmt::format(
						"[REPLAYCHECK] turn {}: {} replayed with other {} than its tick: frames with no tick draw it wrongly",
						turn, name, what));
				}
			}
		},
		[check](uint32_t nodeId, uint32_t flags)
		{
			if (!check)
				mcTextureManager->addTriangle(nodeId, flags);
		});

	for (const SavedLight& s : saved)
	{
		s.light->SetaRGB(s.rgb);
		s.light->intensity = s.intensity;
		s.light->active = s.active;
	}
	TG_Shape::s_listOfLights = frameLights;
	TG_Shape::s_numLights = frameNumLights;
	Camera::HazeFactor = frameHaze;
	drawReplaying = false;
	return true;
}

bool mc2::sim::drawReplayRun (long turn)
{
	return replayRecord(turn, false);
}

void mc2::sim::drawReplayCheck (long turn)
{
	if (replayCheckOn())
		replayRecord(turn, true);
}

//-------------------------------------------------------------------------------
// stops at the terminator and cuts a long line to the 1024-byte buffer the
// callers pass (remaster a72da200f)
void GetNextLine (char *rawData, char *result)
{
	mslNextLineAfterFirstNewline(rawData, result);
}
	
//-------------------------------------------------------------------------------
bool useSlerping = false;
extern bool useVertexLighting;
extern bool useFaceLighting;
bool useShadows = true;
extern bool silentMode;			//Used for automated builds to keep errors from popping up.

//-------------------------------------------------------------------------------
// TG_TypeMultiShape
//-------------------------------------------------------------------------------
// TG_MultiShape & TG_TypeMultiShape
//This function copies the entire multi-shape to the new pointer.
//It does malloc and the newShape is a completely independant copy
//That must be destroyed or memory will leak!
TG_MultiShapePtr TG_TypeMultiShape::CreateFrom (void)
{
	TG_MultiShapePtr newShape = NULL;
	newShape = new TG_MultiShape;
	gosASSERT(newShape != NULL);
	
#ifdef _DEBUG
	if (numTG_TypeShapes == 0)
		STOP(("Tried to create a shape with no data Named %s",shapeName));
#endif

	//listOfShapes
	newShape->numTG_Shapes = numTG_TypeShapes;
	newShape->listOfShapes = (TG_ShapeRecPtr)malloc(sizeof(TG_ShapeRec) * numTG_TypeShapes);
	gosASSERT(newShape->listOfShapes != NULL);

	memset(newShape->listOfShapes,0,sizeof(TG_ShapeRec) * numTG_TypeShapes);

	for (long i=0;i<numTG_TypeShapes;i++)
	{
		newShape->listOfShapes[i].node = listOfTypeShapes[i]->CreateFrom();
	}

	//Setup Heirarchy again because pointers are not valid!
	for (int i=0;i<numTG_TypeShapes;i++)
	{
		newShape->listOfShapes[i].parentNode = NULL;
		newShape->listOfShapes[i].currentAnimation = NULL;
		newShape->listOfShapes[i].shapeToWorld = glm::mat4(1.0f);
		newShape->listOfShapes[i].worldToShape = glm::mat4(1.0f);
		newShape->listOfShapes[i].drawToWorld = glm::mat4(1.0f);
		newShape->listOfShapes[i].calcedThisFrame = -1;
		newShape->listOfShapes[i].drawPrevCalced = -1;
		newShape->listOfShapes[i].processMe = true;
		newShape->listOfShapes[i].baseRotation.w = 1.0f;
		newShape->listOfShapes[i].baseRotation.x = 
		newShape->listOfShapes[i].baseRotation.y = 
		newShape->listOfShapes[i].baseRotation.z = 0.0f;

		//----------------------------------------------------------------------------------
		// For each shape, look for another node whose NodeId matches this shape's parentId
		for (long j=0;j<numTG_TypeShapes;j++)
		{
			if (strcmp(newShape->listOfShapes[i].node->myType->getParentId(),newShape->listOfShapes[j].node->myType->getNodeId()) == 0)
			{
				//-------------------------------
				// Found it!
				newShape->listOfShapes[i].parentNode = &(newShape->listOfShapes[j]);
				break;
			}
		}

		//----------------------------------------------------------------------------
		// Do NOT need to reset nodeCenters as they are correct for each node copied!
	}

	newShape->frameNum = 0.0f;

	newShape->myMultiType = this;
	
	newShape->isHudElement = false;
	newShape->isMarker = false;
	
	return newShape;
}	

//-------------------------------------------------------------------------------
long TG_TypeMultiShape::LoadBinaryCopy (const char *fileName)
{
	File binFile;
	long result = binFile.open(fileName);
	if (result != NO_ERR)
		return -1;
	
	DWORD version = binFile.readInt();
	if (version == CURRENT_SHAPE_VERSION)
	{
		numTG_TypeShapes = binFile.readInt();
		numTextures = binFile.readInt();
	
		//ListOfTextures
		if (numTextures)
		{
			listOfTextures = (TG_TexturePtr)malloc(sizeof(TG_Texture) * numTextures);
			gosASSERT(listOfTextures != NULL);
		
			binFile.read((MemoryPtr)listOfTextures,sizeof(TG_Texture) * numTextures);
		}
		else
		{
			listOfTextures = NULL;
		}
	
		//listOfShapes
		listOfTypeShapes = (TG_TypeNodePtr *)malloc(sizeof(TG_TypeNodePtr) * numTG_TypeShapes);
		gosASSERT(listOfTypeShapes != NULL);
	
		memset(listOfTypeShapes,0,sizeof(TG_TypeNodePtr) * numTG_TypeShapes);
	
		for (long i=0;i<numTG_TypeShapes;i++)
		{
			int nodeType = binFile.readInt();
			
			if (nodeType == SHAPE_NODE)
			{
				listOfTypeShapes[i] = new TG_TypeShape;
				listOfTypeShapes[i]->init();
				listOfTypeShapes[i]->LoadBinaryCopy(binFile);
			}
			else if (nodeType == TYPE_NODE)
			{
				listOfTypeShapes[i] = new TG_TypeNode;
				listOfTypeShapes[i]->init();
				listOfTypeShapes[i]->LoadBinaryCopy(binFile);
			}
			else
			{
				// a node type this code does not know (mod data): its size is
				// unknown, so the rest of the file cannot be read. Keep the
				// nodes read so far instead of using the NULL slots below.
				numTG_TypeShapes = i;
				break;
			}
		}

		if (numTG_TypeShapes == 0)
			return -1;	// nothing usable: fail as a missing file does

		//Setup Heirarchy again because pointers are not valid!
		for (int i=0;i<numTG_TypeShapes;i++)
		{
			//----------------------------------------------------------------------------
			// Do NOT need to reset nodeCenters as they are correct for each node copied!
			
			//--------------------------------------------------------
			//ONLY use nodes which are not spotlight or _PAB or LOS_
			if ((S_strnicmp(listOfTypeShapes[i]->getNodeId(),"_PAB",4) != 0) &&
				(S_strnicmp(listOfTypeShapes[i]->getNodeId(),"LOS_",4) != 0) && 
				(S_strnicmp(listOfTypeShapes[i]->getNodeId(),"SpotLight",9) != 0))
			{
				//------------------------------------------------------------------
				// Scan list of vertices and create minBox, maxBox and extentRadius
				for (long j=0;j<listOfTypeShapes[i]->GetNumTypeVertices();j++)
				{
					glm::vec3 relNodeCenter;
					relNodeCenter = listOfTypeShapes[i]->GetRelativeNodeCenter();
					
					TG_TypeShapePtr typeShape = (TG_TypeShapePtr)listOfTypeShapes[i];
					
					if (minBox.x > typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x)
						minBox.x = typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x;
												 
					if (maxBox.x < typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x)
						maxBox.x = typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x;
												 
					if (minBox.y > typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y)
						minBox.y = typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y;
												 
					if (maxBox.y < typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y)
						maxBox.y = typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y;
												 
					if (minBox.z > typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z)
						minBox.z = typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z;
												 
					if (maxBox.z < typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z)
						maxBox.z = typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z;
				}
			}
		}
	
		float minBoxLength = glm::length(minBox);
		float maxBoxLength = glm::length(maxBox);
		if (minBoxLength > extentRadius)
			extentRadius = minBoxLength;
			
		if (maxBoxLength > extentRadius)
			extentRadius = maxBoxLength;
	}
	else
	{
		return -1;
	}

	return 0;
}	

//-------------------------------------------------------------------------------
void TG_TypeMultiShape::SaveBinaryCopy (const char *fileName, const char *sourceName)
{
	File binFile;
	binFile.create(gos_CachePathBeside(fileName,sourceName).c_str());	// with mods, beside its source (gos_mods.h)

    //sebi    
	binFile.writeInt(CURRENT_SHAPE_VERSION);
	binFile.writeInt(numTG_TypeShapes);
	binFile.writeInt(numTextures);
	
	//ListOfTextures
	if (numTextures)
	{
		binFile.write((MemoryPtr)listOfTextures,sizeof(TG_Texture) * numTextures);
	}
	
	//listOfShapes
	for (long i=0;i<numTG_TypeShapes;i++)
	{
		listOfTypeShapes[i]->SaveBinaryCopy(binFile);
	}
}	

//-------------------------------------------------------------------------------
void TG_TypeMultiShape::destroy (void)
{
	for (long i=0;i<numTG_TypeShapes;i++)
	{
		if (listOfTypeShapes[i])
		{
			listOfTypeShapes[i]->destroy();
			delete listOfTypeShapes[i];
			listOfTypeShapes[i] = NULL;
		}
	}

	if (listOfTypeShapes)
		free(listOfTypeShapes);
		
	listOfTypeShapes = NULL;

	if (listOfTextures)
		free(listOfTextures);
	listOfTextures= NULL;

	numTextures = 0;
	numTG_TypeShapes = 0;
	
#ifdef _DEBUG
	if (shapeName)
	{
		free(shapeName);
		shapeName = NULL;
	}
#endif
}	

//-------------------------------------------------------------------------------
void TG_MultiShape::destroy (void)
{
	// a record of this shape's last transform goes with it (draw_replay.h)
	drawReplayForget(this);

	for (long i=0;i<numTG_Shapes;i++)
	{
		if (listOfShapes[i].node)
		{
			// Made with placement new in CreateFrom; ~TG_Shape calls destroy().
			listOfShapes[i].node->~TG_Shape();
			free(listOfShapes[i].node);
		}
	}

	if (listOfShapes)
		free(listOfShapes);
	listOfShapes = NULL;	

	numTG_Shapes = 0;

	delete drawnModel;
	drawnModel = nullptr;
	drawnFrom = nullptr;
}	

//-------------------------------------------------------------------------------
//Function returns 0 if OK.  -1 if file not found or file not ASE Format.
//Function runs through each piece of ASE file and creates a separate
//TG_Shape for each one.  First pass is count number of GEOMOBJECTS.
//Second pass is load each one.
long TG_TypeMultiShape::LoadTGMultiShapeFromASE (const char *fileName, bool forceMakeBinary, IProviderEngine* armProvider)
{
	//-----------------------------------------------------
	// Fully loads and parses an ASE File.  These files are
	// output by 3D Studio MAX's ASCII Scene Exporter.

	//------------------------------------------------------
	// New!  Checks for Binary file to load instead.
	//
	// If Binary is older or equal to ASE, re-parses ASE and
	// saves binary.
	//
	// If Binary does not exist, does the above, too!
	// 
	// If Binary exists and is newer, just loads that.
	// MUCH FASTER!
	//
	bool makeBinary = false;

	// Only the name is used; _splitpath wrote a long data path past it.
	char name[MAX_PATH];
	splitPathName(fileName,name,sizeof(name));

#ifdef _DEBUG
	shapeName = (char *)malloc(strlen(name) + 1);
	strcpy(shapeName,name);
#endif
	
	FullPathFileName binaryFileName;
	binaryFileName.init(tglPath,name,".tgl");
	
	//Load Table is as follows:
	//	ASE		TGL		FST			Result:
	//	0		0		0			STOP
	//	0		0		1			OK to load if Shape version good, STOp Otherwise
	//	0		1		0			Same as above
	//	0		1		1			Same as above
	//	1		0		0			Set MakeBinary true.
	//	1		0		1			Set MakeBinary true.
	//	1		1		0			If TGL older then ase, set Make Bindary true.
	//	1		1		1			Same as above.
	//	A mod's ASE or TGL is used over the other one below it, whatever their times (derived_file.h).

	if( !forceMakeBinary)
	{
		if (!fileExists(fileName, FILE_ON_DISK) && !fileExists(binaryFileName))		//Line 0
		{
	#ifdef _DEBUG
	//		if (!silentMode)
	//			PAUSE(("Unable to locate shape data for %s.  No ASE or TGL File",fileName));
	#endif
			makeBinary = true;
		}
		else if (!fileExists(fileName, FILE_ON_DISK) && fileExists(binaryFileName))	//Line 1-3
		{
			File binFile;
			
			long result = binFile.open(binaryFileName);
			if (result != NO_ERR)
			{
				if (!silentMode)
					STOP(("Unable to locate shape data for %s.	TGL File BAD Format",fileName));
			}
			else
			{
				int versionId = binFile.readInt();
				if (versionId != CURRENT_SHAPE_VERSION)
				{
					if (!silentMode)
						STOP(("Unable to locate shape data for %s.	TGL File BAD Format",fileName));
				}
			}
		}
		else if (derivedNeedsMaking(fileName,static_cast<const char*>(binaryFileName)))	//Line 4-7
		{
			makeBinary = true;
		}
	}
	else
	{
		makeBinary = true;
	}

	if (!makeBinary)
	{
		return (LoadBinaryCopy(binaryFileName));
	}
	else
	{
		//------------------------------------------
		// Check if exists 
		if (!gos_FileExists(fileName))
			return(-1);

		long aseFileSize = gos_FileSize(fileName);
	
		//---------------------------------------
		// Create Buffer to read entire file into
		BYTE *aseContents = (BYTE *)malloc(aseFileSize+1);
		gosASSERT(aseContents != NULL);
	
		//---------------------------------------
		// Open File and read it and close it
		HGOSFILE aseFile;
		gos_OpenFile(&aseFile,fileName,READONLY);
	
#ifdef _DEBUG
		long dataRead = 
#endif
		gos_ReadFile(aseFile,aseContents,aseFileSize);
		gosASSERT(dataRead == aseFileSize);
	
		gos_CloseFile(aseFile);
	
		aseContents[aseFileSize] = 0;
	
		//----------------------------------------
		// Check for valid ASE Header data.
		if (S_strnicmp(ASE_HEADER,(char *)aseContents,strlen(ASE_HEADER)) != 0)
			return(-1);
		
		//---------------------------------------
		// Texture Data Next.
		//If the Material Class is Standard, ONLY one texture possible.
		//If the Material Class is Sub-Object, Multiple textures possible.
		char textureId[256];
		char *textureData;
	
		char numberData[256];
		sprintf(textureId,ASE_MATERIAL_COUNT);
		textureData = strstr((char *)aseContents,textureId);
		if (!textureData)
			return(-1);
	
		textureData += strlen(ASE_MATERIAL_COUNT)+1;
		GetNumberData(textureData,numberData);
		long numMaterials = atol(numberData);
	
		numTextures = 0;
		unsigned char *aseBuffer = aseContents;
		for (long nmt=0;nmt<numMaterials;nmt++)
		{
			sprintf(textureId,ASE_MATERIAL_CLASS);
			textureData = strstr((char *)aseBuffer,textureId);
			if (!textureData)
				return(-1);
	
			textureData += strlen(ASE_MATERIAL_CLASS)+1;
			GetWordData(textureData,numberData);
	
			if (strstr(numberData,"Standard"))
			{
				numTextures++;
			}
			else if (strstr(numberData,"Multi"))
			{
				//----------------------------------------------------
				//NOT SUPPORTED YET!  Multiple Textures per building!
				// Support NOW!  Must have trees!
				textureData = strstr(textureData,ASE_SUBMATERIAL_COUNT);
				gosASSERT(textureData != NULL);
	
				textureData += strlen(ASE_SUBMATERIAL_COUNT);
				GetNumberData(textureData,numberData);
	
				numTextures += atol(numberData);
			}
	
			aseBuffer = (unsigned char *)textureData;
		}

		IProviderAssetPtr armAssetPtr = NULL;
		if (armProvider)
		{
			armAssetPtr = armProvider->OpenAsset(fileName, 
				AssetType_Physical, ProviderType_Primary);
			armAssetPtr->AddProperty("Type", "Shape");
		}
	
		if (numTextures)
		{
			numTextures *= 2;
			listOfTextures = (TG_TexturePtr)malloc(sizeof(TG_Texture) * numTextures);
			gosASSERT(listOfTextures != NULL);
			memset(listOfTextures,0x0,sizeof(TG_Texture) * numTextures);

			char *txmData = (char *)aseContents;
			for (int i=0;i<(numTextures/2);i++)
			{
				//-------------------------------------------------------------------------------
				// Get and store texture Name.  Will need multiple for Multi-Sub if implemented
				char textId[256];
                // sebi: looks like if there is only one texture then ASE_MATERIAL_BITMAP_ID has no index
				// anyway original code is incorrect, because it passes i but has no format specifier for it
				//sprintf(textId,"%s",ASE_MATERIAL_BITMAP_ID,i);
				sprintf(textId, "%s", ASE_MATERIAL_BITMAP_ID);
		
				char *txmTemp = txmData;
				txmData = strstr(txmData,textId);
				
				if (txmData == NULL)
				{
#ifdef _DEBUG
					if (!silentMode)
						PAUSE(("WARNING: Material ID %d in Shape %s has no Texture Bitmap!!",(i+1),fileName));
#endif						
					txmData = txmTemp;
					strcpy(listOfTextures[i].textureName,"NULLTXM");
				}
				else
				{
					txmData += strlen(textId);
					GetNameData(txmData,listOfTextures[i].textureName);
				}
				
				if (listOfTextures[i].textureName[0] == 0)
				{
					strcpy(listOfTextures[i].textureName,"NULLTXM");
				}
				
				// ARM
				if (armAssetPtr && strcmp(listOfTextures[i].textureName, "NULLTXM") != 0) 
				{				
					// The filenames refer to art files on some share (\\aas1), just get the base filename
					// and assume it's in the "Data\TGL\128\" directory
					char * baseFilename = strrchr(listOfTextures[i].textureName, PATH_SEPARATOR_AS_CHAR);
					
					if (baseFilename)
					{
						char localFilename[1024] = "Data" PATH_SEPARATOR "TGL" PATH_SEPARATOR "128" PATH_SEPARATOR;
						strcat(localFilename, baseFilename+1);
						armAssetPtr->AddRelationship("Texture", localFilename);
					}
					else
					{
						armAssetPtr->AddRelationship("Texture", listOfTextures[i].textureName);
					}
				}

				listOfTextures[i].mcTextureNodeIndex = 0xffffffff;
				listOfTextures[i].gosTextureHandle = 0xffffffff;
				listOfTextures[i].textureAlpha = false;
			}
			
   			for (int i=(numTextures/2);i<numTextures;i++)
   			{
   				//-------------------------------------------------------------------------------
   				// add the word Shadow the texture name so we can load shadows if we need to!
   				strncpy(listOfTextures[i].textureName,listOfTextures[i-(numTextures/2)].textureName,strlen(listOfTextures[i-(numTextures/2)].textureName)-4);
   				strcat(listOfTextures[i].textureName,"X.tga");
   				listOfTextures[i].mcTextureNodeIndex = 0xffffffff;
				listOfTextures[i].gosTextureHandle = 0xffffffff;
   				listOfTextures[i].textureAlpha = true;
   			}

			for (int i=0;i<numTextures;i++)
			{
				// Try to touch all of the textures we need.
				char txmName[1024];
				GetTextureName(i,txmName,256);
		
				FullPathFileName textureName;
				objectTextureName(textureName,txmName);

				if( fileExists(textureName) == 1 )
				{
					File *touchTexture = new File();
					touchTexture->open(textureName);
					touchTexture->close();
					delete touchTexture;
				}
			}
		}
		else
			listOfTextures = NULL;
	
		//------------------------------------------------------------
		// FIRST PASS.  Count number of GEOMObjects & HelperObjects
		numTG_TypeShapes = 0;
		char *aseScan = (char *)aseContents;
		aseScan = strstr(aseScan,ASE_OBJECT);
		while (aseScan != NULL)
		{
			numTG_TypeShapes++;
			aseScan += strlen(ASE_OBJECT)+1;
			aseScan = strstr(aseScan,ASE_OBJECT);
		}
	
		aseScan = (char *)aseContents;
		aseScan = strstr(aseScan,ASE_HELP_OBJECT);
		while (aseScan != NULL)
		{
			//--------------------------------------------------------
			// Check if NodeName is handle_ or WORLD.  These are bad!
			// Do not count them!
			aseScan = strstr(aseScan,ASE_NODE_NAME);
			gosASSERT(aseScan != NULL);								//Node must have a NAME, right?
			aseScan += strlen(ASE_NODE_NAME)+1;
	
			char chkWord[512];
			GetWordData(aseScan,chkWord);
	
			if (strstr(chkWord,"handle_") == NULL && strstr(chkWord,"World") == NULL)
			{
				numTG_TypeShapes++;
			}
	
			aseScan += strlen(ASE_HELP_OBJECT)+1;
			aseScan = strstr(aseScan,ASE_HELP_OBJECT);
		}
	
		listOfTypeShapes = (TG_TypeNodePtr *)malloc(sizeof(TG_TypeNodePtr) * (numTG_TypeShapes+1));
		gosASSERT(listOfTypeShapes != NULL);
	
		memset(listOfTypeShapes,0,sizeof(TG_TypeNodePtr) * (numTG_TypeShapes+1));
	
		//------------------------------------------------------------
		// SECOND PASS.  Load HelperObjects.
		long startIndex = 0;
	
		aseScan = (char *)aseContents;
		aseScan = strstr(aseScan,ASE_HELP_OBJECT);
		while (aseScan != NULL)
		{
			listOfTypeShapes[startIndex] = new TG_TypeNode;
			listOfTypeShapes[startIndex]->init();
	
			//---------------------------------------------------
			// Calling from top will load just first HELPEROBJECT!
			// We now make the "top" the start of each HELPEROBJECT!
			// DO NOT LOAD handle_ helpers and WORLD halpers.
			// Decrement number of shapes accordingly.
			char *aseEnd = aseScan + strlen(ASE_HELP_OBJECT)+1;
			aseEnd = strstr(aseEnd,ASE_HELP_OBJECT);
	
			if (aseEnd)
			{
				char *aseData = (char *)malloc(aseFileSize+1);
				ZeroMemory(aseData, aseFileSize+1);
				memcpy(aseData,aseScan,aseEnd - aseScan);
	
				//--------------------------------------------------------
				// Check if NodeName is handle_ or WORLD.  These are bad!
				// Do not count them!
				aseScan = strstr(aseScan,ASE_NODE_NAME);
				gosASSERT(aseScan != NULL);								//Node must have a NAME, right?
				aseScan += strlen(ASE_NODE_NAME)+1;
	
				char chkWord[512];
				GetWordData(aseScan,chkWord);
	
				//-------------------------------------------------------------------
				// Is this a forbidden helper object?
				if ((strstr(chkWord,"handle") == NULL) && (strstr(chkWord,"World") == NULL))
				{
					long parseResult = listOfTypeShapes[startIndex]->MakeFromHelper((unsigned char *)aseData,fileName);
					if (parseResult != 0)
						return(parseResult);
	
					startIndex++;
				}
	
				free(aseData);
			}
			else
			{
				//--------------------------------------------------------
				// Check if NodeName is handle_ or WORLD.  These are bad!
				// Do not count them!
				char *scanStart = aseScan;
				scanStart = strstr(scanStart,ASE_NODE_NAME);
				gosASSERT(scanStart != NULL);								//Node must have a NAME, right?
				scanStart += strlen(ASE_NODE_NAME)+1;
	
				char chkWord[512];
				GetWordData(scanStart,chkWord);
	
				//-------------------------------------------------------------------
				// Is this a forbidden helper object?
				if ((strstr(chkWord,"handle") == NULL) && (strstr(chkWord,"World") == NULL))
				{
					//-------------------------------------------------------------------
					long parseResult = listOfTypeShapes[startIndex]->MakeFromHelper((unsigned char *)aseScan,fileName);
					if (parseResult != 0)
						return(parseResult);
	
					startIndex++;
				}
			}
	
			aseScan += strlen(ASE_HELP_OBJECT);
			aseScan = strstr(aseScan,ASE_HELP_OBJECT);
		}
	
		//------------------------------------------------------------
		// THIRD PASS.  Load GeomObjects.
		aseScan = (char *)aseContents;
		aseScan = strstr(aseScan,ASE_OBJECT);
		while (aseScan != NULL)
		{
			listOfTypeShapes[startIndex] = new TG_TypeShape;
			listOfTypeShapes[startIndex]->init();
			listOfTypeShapes[startIndex]->CreateListOfTextures(listOfTextures,numTextures);
	
			//---------------------------------------------------
			// Calling from top will load just first GEOMOBJECT!
			// We now make the "top" the start of each GEOMOBJECT!
			char *aseEnd = aseScan + strlen(ASE_OBJECT)+1;
			aseEnd = strstr(aseEnd,ASE_OBJECT);
	
			if (aseEnd)
			{
				char *aseData = (char *)malloc(aseFileSize+1);
				ZeroMemory(aseData, aseFileSize+1);
				memcpy(aseData,aseScan,aseEnd - aseScan);
				
				long parseResult = listOfTypeShapes[startIndex]->ParseASEFile((unsigned char *)aseData,fileName);
				if (parseResult != 0)
					return(parseResult);
	
				free(aseData);
			}
			else
			{
				long parseResult = listOfTypeShapes[startIndex]->ParseASEFile((unsigned char *)aseScan,fileName);
				if (parseResult != 0)
					return(parseResult);
			}
	
			startIndex++;
			aseScan += strlen(ASE_OBJECT)+1;
			aseScan = strstr(aseScan,ASE_OBJECT);
		}
	
 		//------------------------------------------------------------------
		// FOURTH PASS.  Setup Heirarchy ALWAYS or NO Shape BOUNDS!!!
		{
			aseScan = (char *)aseContents;
			for (long i=0;i<numTG_TypeShapes;i++)
			{
				//----------------------------------------------------------------------------------
				// For each shape, look for another node whose NodeId matches this shape's parentId
				TG_TypeNodePtr parentNode = NULL;
				for (long j=0;j<numTG_TypeShapes;j++)
				{
					if (strcmp(listOfTypeShapes[i]->getParentId(),listOfTypeShapes[j]->getNodeId()) == 0)
					{
						parentNode = listOfTypeShapes[j];
						break;
					}
				}
	
				listOfTypeShapes[i]->movePosRelativeCenterNode();
	
				if (parentNode)
					listOfTypeShapes[i]->MoveNodeCenterRelative(parentNode->GetNodeCenter());
					
				//--------------------------------------------------------
				//ONLY use nodes which are not spotlight or _PAB or LOS_
				if ((S_strnicmp(listOfTypeShapes[i]->getNodeId(),"_PAB",4) != 0) &&
					(S_strnicmp(listOfTypeShapes[i]->getNodeId(),"LOS_",4) != 0) && 
					(S_strnicmp(listOfTypeShapes[i]->getNodeId(),"SpotLight",9) != 0))
				{
				
					//------------------------------------------------------------------
					// Scan list of vertices and create minBox, maxBox and extentRadius
					for (int j=0;j<listOfTypeShapes[i]->GetNumTypeVertices();j++)
					{
						glm::vec3 relNodeCenter;
						relNodeCenter = listOfTypeShapes[i]->GetRelativeNodeCenter();
						
						TG_TypeShapePtr typeShape = (TG_TypeShapePtr)listOfTypeShapes[i];
						if (minBox.x > typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x)
							minBox.x = typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x;
													 
						if (maxBox.x < typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x)
							maxBox.x = typeShape->listOfTypeVertices[j].position.x + relNodeCenter.x;
													 
						if (minBox.y > typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y)
							minBox.y = typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y;
													 
						if (maxBox.y < typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y)
							maxBox.y = typeShape->listOfTypeVertices[j].position.y + relNodeCenter.y;
													 
						if (minBox.z > typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z)
							minBox.z = typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z;
													 
						if (maxBox.z < typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z)
							maxBox.z = typeShape->listOfTypeVertices[j].position.z + relNodeCenter.z;
					}
				}
			}
		
			float minBoxLength = glm::length(minBox);
			float maxBoxLength = glm::length(maxBox);
			if (minBoxLength > extentRadius)
				extentRadius = minBoxLength;
				
			if (maxBoxLength > extentRadius)
				extentRadius = maxBoxLength;
		}

		if (armAssetPtr != NULL)
		{
			armAssetPtr->Close();
		}
	
		free(aseContents);
		aseContents = NULL;

		//LoadBinaryCopy makes these; a shape parsed from its ASE file needs
		//them too, or the shader draw path (VR) draws nothing for it
		for (long i=0;i<numTG_TypeShapes;i++)
		{
			if (listOfTypeShapes[i])
				listOfTypeShapes[i]->CreateGPUBuffers();
		}
	
		SaveBinaryCopy(binaryFileName,fileName);
	}

	return(0);
}	

//-------------------------------------------------------------------------------
//Function returns 0 if OK.  realLength if textureName is longer then nameLength-1.
//Returns -1 if texture requested is out of range.
//This function digs the texture name(s) out of the ASE file so that the
//User can load and manage them anyway they want to.
long TG_TypeMultiShape::GetTextureName (DWORD textureNum, char *tName, long nameLength)
{
	if (textureNum >= numTextures)
		return(-1);
		
	char baseName[512];
	char extension[256];
	_splitpath(listOfTextures[textureNum].textureName,NULL,NULL,baseName,extension);

	char basePath[1024];
	sprintf(basePath,"%s%s",baseName,extension);

	if (nameLength < (strlen(basePath)+1))
		return(strlen(basePath)+1);
		
	strcpy(tName,basePath);
	return(0);
}	

//-------------------------------------------------------------------------------
//Function returns 0 if OK.  -1 if textureNum is out of range of numTextures.
// Assigns a MCTextureNodeIndex to this NOT a GOS handle anymore.  Must go through
// cache in case of too many handles.
long TG_TypeMultiShape::SetTextureHandle (DWORD textureNum, DWORD gosTextureHandle)
{
	if (textureNum >= numTextures)
		return(-1);

	listOfTextures[textureNum].mcTextureNodeIndex = gosTextureHandle;
	listOfTextures[textureNum].gosTextureHandle = 0xffffffff;

	return(0);
}	

//-------------------------------------------------------------------------------
//Function returns 0 if OK.  -1 if textureNum is out of range of numTextures.
//This function takes the gosTextureHandle passed in and assigns it to the
//textureNum entry of the listOfTextures;
long TG_TypeMultiShape::SetTextureAlpha (DWORD textureNum, bool alphaFlag)
{
	if (textureNum >= numTextures)
		return(-1);

	listOfTextures[textureNum].textureAlpha = alphaFlag;

	return(0);
}	

//-------------------------------------------------------------------------------
//This function rotates the heirarchy from this node down.  Used for torso twists, arms, etc.
long TG_MultiShape::SetNodeRotation (const char *nodeName, const glm::quat &rot)
{
	for (long i=0;i<numTG_Shapes;i++)
	{
		if (S_stricmp(listOfShapes[i].node->myType->getNodeId(),nodeName) == 0)
		{
			//-------------------------------
			// Found it!
			listOfShapes[i].baseRotation = rot;
			return i;
		}
	}

	return -1;
}	

//----------------------------------------------------------------------------------------------------
//This function returns the world translated position of the vertex asked for with rotation applied.
glm::vec3 TG_MultiShape::GetShapeVertexInEditor(long shapeNum, long vertexNum, float rotation)
{
	glm::vec3 result;
	result.x = result.y = result.z = 0.0f;
	
	if ((shapeNum >= 0) && (shapeNum < numTG_Shapes) && 
		(vertexNum >= 0) && (vertexNum < myMultiType->listOfTypeShapes[shapeNum]->GetNumTypeVertices()))
	{
		//-------------------------------
		// Get the vertex in question.
		glm::vec3 vertexPos;
		TG_TypeShapePtr typeShape = (TG_TypeShapePtr)myMultiType->listOfTypeShapes[shapeNum];
		vertexPos.x = -(typeShape->listOfTypeVertices[vertexNum].position.x + typeShape->GetRelativeNodeCenter().x + GetRootNodeCenter().x);
		vertexPos.z = typeShape->listOfTypeVertices[vertexNum].position.y + typeShape->GetRelativeNodeCenter().y + GetRootNodeCenter().y; 
		vertexPos.y = typeShape->listOfTypeVertices[vertexNum].position.z + typeShape->GetRelativeNodeCenter().z + GetRootNodeCenter().z;
		
		//---------------------------------------
		// Rotate vertex if rotation is NON-zero
		if (rotation != 0.0f)
		{
			Rotate(vertexPos,rotation);
		}
		
		result = vertexPos;


	}
	
	return result;
}

//----------------------------------------------------------------------------------------------------
//This function returns the world translated position of the vertex asked for with rotation applied.
glm::vec3 TG_MultiShape::GetShapeVertexInWorld(long shapeNum, long vertexNum, float rotation)
{
	glm::vec3 result;
	result.x = result.y = result.z = 0.0f;

	if ((shapeNum >= 0) && (shapeNum < numTG_Shapes) && 
		(vertexNum >= 0) && (vertexNum < myMultiType->listOfTypeShapes[shapeNum]->GetNumTypeVertices()))
	{
		//-------------------------------
		// Get the vertex in question.
		glm::vec3 vertexPos;
		TG_TypeShapePtr typeShape = (TG_TypeShapePtr)myMultiType->listOfTypeShapes[shapeNum];
		
		vertexPos = mc2::math::transformPoint(typeShape->listOfTypeVertices[vertexNum].position, listOfShapes[shapeNum].shapeToWorld);
		
		result.x = -vertexPos.x;
		result.y = vertexPos.z;
		result.z = vertexPos.y;
		
		//---------------------------------------
		// Rotate vertex if rotation is NON-zero
		if (rotation != 0.0f)
		{
			Rotate(result,rotation);
		}
	}
	
	return result;
}

//-------------------------------------------------------------------------------
//This function sets the fog values for the shape.  Straight fog right now.
void TG_MultiShape::SetFogRGB (DWORD fRGB, float valley)
{
	for (long i=0;i<numTG_Shapes;i++)
	{
		listOfShapes[i].node->SetFogRGB(fRGB, valley);
	}
}	

//-------------------------------------------------------------------------------
//This function sets the list of lights used by the TransformShape function
//to light the shape.
//Function returns 0 if lightList entries are all OK.  -1 otherwise.
//
long TG_MultiShape::SetLightList (TG_LightPtr *lightList, DWORD nLights)
{
	//-----------------------------------------------------
	// Static member of TG_Shape.  Only need to call once.
	// NOT a static function in case lights need to change
	// on a shape by shape basis!
	return (listOfShapes[0].node->SetLightList(lightList,nLights));
}	

//-------------------------------------------------------------------------------
//Where a node is, in the game's axes (z up; the engine's are y up, with x the other way), as of the last TransformMultiShape.
static glm::vec3 nodePosition (const glm::mat4 &shapeToWorld)
{
	const glm::vec3 translation = mc2::math::getTranslation(shapeToWorld);
	return glm::vec3(-translation.x,translation.z,translation.y);
}

//-------------------------------------------------------------------------------
glm::vec3 TG_MultiShape::GetTransformedNodePosition (const char *nodeId)
{
	long i=0;

	glm::vec3 result;
	result.x = result.y = result.z = 0.0f;
	
	for (i=0;i<numTG_Shapes;i++)
	{
		//-----------------------------------------------------------------
		// Scan through the list of shapes and dig out the number needed.
		// DO NOT UPDATE THE HEIRARCHY!!!!
		// This thing may not have updated itself this turn yet!!!
		if (S_stricmp(listOfShapes[i].node->myType->getNodeId(),nodeId) == 0)
		{
			return nodePosition(listOfShapes[i].shapeToWorld);
		}
	}
	
	return result;
}

//-------------------------------------------------------------------------------
glm::vec3 TG_MultiShape::GetTransformedNodePosition (long nodeId)
{
	glm::vec3 result;
	result.x = result.y = result.z = 0.0f;
	
	if ((nodeId >= 0) && (nodeId < numTG_Shapes))
	{
		return nodePosition(listOfShapes[nodeId].shapeToWorld);
	}
	
	return result;
}

#if 0
void TG_MultiShape::GatherLightsForShape(const int shape_index, TG_HWLights& lights, size_t& num_lights)
{
	num_lights = 0;
    const TG_ShapeRecPtr sh = &listOfShapes[shape_index];

	for (int iLight = 0; iLight < TG_Shape::s_numLights; iLight++)
	{
		if(num_lights == 16)
			break;
			
		if ((TG_Shape::s_listOfLights[iLight] != NULL) && (TG_Shape::s_listOfLights[iLight]->active))
		{

            glm::mat4 light2shape;
            light2shape = mc2::math::multiplyAffine(TG_Shape::s_listOfLights[iLight]->lightToWorld, sh->worldToShape);
            memcpy(lights.lightToShape[num_lights], &light2shape[0][0], 12 * sizeof(float));

            const DWORD type = TG_Shape::s_listOfLights[iLight]->lightType;
            lights.lightDir[num_lights][3] = (float)type;

            switch (type)
            {
                case TG_LIGHT_AMBIENT:
                    break;

                case TG_LIGHT_INFINITE:
                case TG_LIGHT_INFINITEWITHFALLOFF:
                    {
                        // TODO: just do in shader
                        glm::vec3 uVec;
                        uVec = mc2::math::localForwardInWorld(light2shape);
                        lights.lightDir[num_lights][0] = uVec.x;
                        lights.lightDir[num_lights][1] = uVec.y;
                        lights.lightDir[num_lights][2] = uVec.z;

                        if (sh->parentNode == NULL)
                        {
                            memcpy(lights.rootLightDir[num_lights], lights.lightDir[iLight], 3*sizeof(float));
                        }
                    }
                    break;

                case TG_LIGHT_POINT:
                    {
                        {
                            glm::vec3 lightPos;
                            lightPos = TG_Shape::s_listOfLights[iLight]->direction;

                            glm::vec3 shapePosition;
                            shapePosition = mc2::math::getTranslation(sh->shapeToWorld);

                            shapePosition -= lightPos;
                            shapePosition.y = 0.0f;

                            lights.lightDir[num_lights][0] = shapePosition.x;
                            lights.lightDir[num_lights][1] = shapePosition.y;
                            lights.lightDir[num_lights][2] = shapePosition.z;
                        }

                        if (sh->parentNode == NULL)
                        {
                            memcpy(lights.rootLightDir[num_lights], lights.lightDir[iLight], 3*sizeof(float));
                        }
                    }
                    break;

                case TG_LIGHT_TERRAIN:
                    {
                        if (TG_Shape::s_listOfLights[iLight] != NULL)
                        {
                            glm::vec3 lightPos;
                            lightPos = TG_Shape::s_listOfLights[iLight]->direction;

                            glm::vec3 shapePosition;
                            shapePosition = mc2::math::getTranslation(sh->shapeToWorld);

                            shapePosition -= lightPos;
                            shapePosition.y = 0.0f;

                            lights.lightDir[num_lights][0] = shapePosition.x;
                            lights.lightDir[num_lights][1] = shapePosition.y;
                            lights.lightDir[num_lights][2] = shapePosition.z;
                        }

                        if (sh->parentNode == NULL)
                        {
                            memcpy(lights.rootLightDir[num_lights], lights.lightDir[iLight], 3*sizeof(float));
                        }
                    }
                    break;

                case TG_LIGHT_SPOT:
                    {
                        glm::vec3 lightPos;
                        lightPos = TG_Shape::s_listOfLights[iLight]->direction;

                        glm::vec3 shapePosition;
                        shapePosition = mc2::math::getTranslation(sh->shapeToWorld);

                        shapePosition -= lightPos;
                        shapePosition.y = 0.0f;

                        lights.lightDir[num_lights][0] = shapePosition.x;
                        lights.lightDir[num_lights][1] = shapePosition.y;
                        lights.lightDir[num_lights][2] = shapePosition.z;

                        lightPos = TG_Shape::s_listOfLights[iLight]->spotDir;
                        shapePosition = mc2::math::getTranslation(sh->shapeToWorld);

                        shapePosition -= lightPos;
                        shapePosition.y = 0.0f;

                        lights.spotDir[num_lights][0] = shapePosition.x;
                        lights.spotDir[num_lights][1] = shapePosition.y;
                        lights.spotDir[num_lights][2] = shapePosition.z;

                        if (sh->parentNode == NULL)
                        {
                            memcpy(lights.rootLightDir[num_lights], lights.spotDir[iLight], 3*sizeof(float));
                        }
                    }
                    break;

                default:
                    STOP(("Unknown light type id: %d", type));
            }

            num_lights++;
        }
    }
}
#endif

//-------------------------------------------------------------------------------
//This function does the actual transform math, clip checks and lighting math.
//The matrices passed in are the translation/rotation matrix for the shape and
//Its inverse.  Also will animate.
//Function returns -1 if all vertex screen positions are off screen.
//Function returns 0 if any one vertex screen position is off screen.
//Function returns 1 is all vertex screen positions are on screen.
// NOTE:  THIS IS NOT A RIGOROUS CLIP!!!!!!!!!

float yawRotation = 0.0f;

#ifdef LAB_ONLY
__int64 MCTimeTransformandLight 	= 0;
__int64 MCTimeAnimationandMatrix	= 0;
__int64 MCTimePerShapeTransform		= 0;
#endif

long TG_MultiShape::TransformMultiShape (const glm::vec3 &pos, const glm::quat &rot)
{
    // recorded on a tick, to draw again on a frame with no tick (draw_replay.h)
    drawReplayNoteTransform(this, pos, rot);
    // MC2_REPLAY_CHECK: the outermost transform's fingerprint (draw_replay.h);
    // made before inside, so it ends after it
    struct DrawReplayDigest
    {
        TG_MultiShape* shape;
        bool outer;
        explicit DrawReplayDigest (TG_MultiShape* s) : shape(s), outer(replayCheckOn() && !drawReplayLog.inside())
        {
            if (outer)
                drawDigest = ReplayDigest();
        }
        ~DrawReplayDigest ()
        {
            if (!outer)
                return;
            // the lighting: a GPU mesh's light parameters (VR), and the
            // colour and fog the CPU path lit each vertex with
            for (int n = 0; shape->listOfShapes && (n < shape->numTG_Shapes); n++)
            {
                const TG_ShapePtr node = shape->listOfShapes[n].node;
                if (!node)
                    continue;
                digestMix(drawDigest.lights, &node->lightData_, sizeof(node->lightData_));
                // a VR mesh takes its vertices from the pool for its shadow
                // and never lights them: they hold what was there before
                if (node->transformedForPick)
                    continue;
                for (DWORD v = 0; node->listOfVertices && (v < node->numVertices); v++)
                    digestWord(drawDigest.lights, (static_cast<uint64_t>(node->listOfVertices[v].argb) << 32) | node->listOfVertices[v].frgb);
            }
            drawReplayDigestEnd();
        }
        DrawReplayDigest (const DrawReplayDigest&) = delete;
        DrawReplayDigest& operator= (const DrawReplayDigest&) = delete;
    } digest(this);
    DrawReplayInside inside;

    // each node's place on the last tick, kept as a tick is about to compute
    // them anew, so the frames up to the next one draw it between the two
    for (int n = 0; listOfShapes && (n < numTG_Shapes); n++)
    {
        if (listOfShapes[n].calcedThisFrame != turn)
        {
            listOfShapes[n].drawPrevLocal = listOfShapes[n].localShapeToWorld;
            listOfShapes[n].drawPrevCalced = listOfShapes[n].calcedThisFrame;
        }
    }

    // drawn between ticks (draw_blend.h): the nodes' matrices stay the
    // game's, their drawn copies take the blend
    std::optional<DrawBlend> ownBlend;
    // a mod's model drawn in a shape's place takes the shape's blend whole
    const bool blendsNodes = !drawBlendOuter && (drawBlendAlpha >= 0.0f) && (drawBlendAlpha < 1.0f);
    const DrawBlend* blend = drawBlendOuter;
    if (!blend && (ownBlend = drawBlendFor(this, pos, rot)))
        blend = &*ownBlend;
    DrawBlendScope blendScope(blend);

    // a mod's model drawn in this shape's place goes where it goes; this one
    // is still transformed, as the game measures and picks it
    if (TG_MultiShape* model = DrawnModel())
        model->TransformMultiShape(pos, rot);

    //Profile T&L so I can break out GameLogic from T&L
#ifdef LAB_ONLY
    __int64 x;
    x=GetCycles();
#endif
    // -bench: per-eye cost of VR stereo includes this (gos_BenchStageId)
    static const int benchId = gos_BenchStageId("shape_xform");
    gos_BenchStageStart(benchId);

    glm::mat4 	shapeOrigin;
    glm::mat4 	localShapeOrigin;

    mc2::math::buildRotation(shapeOrigin, rot);
    mc2::math::buildTranslation(shapeOrigin, pos);

    yawRotation = mc2::math::eulerFromQuat(rot).yaw;

    //-----------------------------------------------------------------
    // Callers pass every light in the world, and lighting and shadows
    // loop over all of them per vertex. Drop point and spot lights that
    // cannot reach any part of this shape: their falloff is measured from
    // each node's position (horizontally), and every node lies within
    // extentRadius of pos. Twice the radius leaves room for animated limbs.
    // The order of the remaining lights is kept, so results are identical.
    TG_LightPtr* allLights = TG_Shape::s_listOfLights;
    DWORD numAllLights = TG_Shape::s_numLights;
    static TG_LightPtr nearLights[MAX_LIGHTS_IN_WORLD];
    if (allLights && (myMultiType->extentRadius > 0.0f))
    {
        const float reach = 2.0f * myMultiType->extentRadius;
        DWORD numNear = 0;
        for (DWORD iLight = 0; iLight < numAllLights; iLight++)
        {
            TG_LightPtr light = allLights[iLight];
            if (light && light->active &&
                ((light->lightType == TG_LIGHT_POINT) || (light->lightType == TG_LIGHT_SPOT)))
            {
                const float dx = pos.x - light->direction.x;
                const float dz = pos.z - light->direction.z;
                const float maxDist = light->farDistance + reach;
                if ((dx * dx + dz * dz) >= (maxDist * maxDist))
                    continue;
            }
            nearLights[numNear++] = light;
        }
        TG_Shape::s_listOfLights = nearLights;
        TG_Shape::s_numLights = numNear;
    }

    long i=0;
    glm::vec3 camPosition;
    camPosition = mc2::math::getTranslation(*TG_Shape::s_cameraOrigin);

    glm::mat4  shapeToClip;
    glm::vec3 backFacePoint;
    // the camera in the tick pose's frame of a blended shape: each node then
    // finds its back-face point with its own inverse, as unblended
    const glm::vec3 camForNodes = blend ? mc2::math::transformPoint(camPosition, blend->offsetInverse) : camPosition;

    TG_ShapeRecPtr childChain[MAX_NODES];

    for (i=0;i<numTG_Shapes;i++)
    {
        //----------------------------------------------
        // Must set each transform!  Animating Textures!
        for (long j=0;j<myMultiType->numTextures;j++)
        {
            listOfShapes[i].node->myType->SetTextureHandle(j,myMultiType->listOfTextures[j].mcTextureNodeIndex);
            listOfShapes[i].node->myType->SetTextureAlpha(j,myMultiType->listOfTextures[j].textureAlpha); 
        }

        //-----------------------------------------------------------------
        // Heirarchy Animation Code.
        //
        // Simple, really.  For each shape in list, traverse back UP
        // the heirarchy and store the traversal pointers in a temp list.
        // Starting at the TOP of the heirarchy and for each shape, 
        // check if matrix set for that shape. If so, next node down.  If
        // not, copy above matrix into node and apply animation data.
        // Do this until at end of this heirarchy.
        long curChild = 0;
        childChain[curChild] = &listOfShapes[i];
        while (childChain[curChild]->parentNode)
        {
            curChild++;

            // parent links are model data: a cycle must not run past childChain
            // (remaster 14ddd4cf0)
            if (curChild >= MAX_NODES)
            {
            	curChild = MAX_NODES - 1;
            	break;
            }

            childChain[curChild] = childChain[curChild-1]->parentNode;
        }

        long fNum = float2long(frameNum);

        for (int j=curChild;j>=0;j--)
        {
            if (childChain[j]->calcedThisFrame != turn)
            {
                if (j == curChild)		//This is the ROOT Node.
                {
                    //----------------------------------------------------
                    // Top O the hierarchy.  Used passed in shapeMatrices
                    // Apply any animation data, if data is non-NULL
                    if (childChain[j]->currentAnimation)
                    {
                        //--------------------------------------
                        // Slerp between current and next frame
                        glm::quat slerpQuat;
                        slerpQuat.x = slerpQuat.y = slerpQuat.z = 0.0f;
                        slerpQuat.w = 1.0f;

                        // the shape's frame, within this node's track (remaster 53878137a)
                        const long frame = mslClampFrameIndex(fNum, childChain[j]->currentAnimation->numFrames);
                        if (childChain[j]->currentAnimation->quat)
                            slerpQuat = childChain[j]->currentAnimation->quat[frame];

                        //--------------------------------------
                        //First Apply Animation to this local piece of heirarchy.
                        // If piece had base rotation, apply it.  Otherwise, no.
                        glm::quat totalRotation = slerpQuat;
                        if ((childChain[j]->baseRotation.w == 1.0f) && 
                                (childChain[j]->baseRotation.x == 0.0f) &&
                                (childChain[j]->baseRotation.y == 0.0f) && 
                                (childChain[j]->baseRotation.z == 0.0f))
                        {
                        }
                        else
                        {
                            totalRotation = mc2::math::composeQuat(slerpQuat,childChain[j]->baseRotation);
                            mc2::math::normalizeQuat(totalRotation);
                        }

                        mc2::math::buildRotation(localShapeOrigin, totalRotation);

                        if (childChain[j]->currentAnimation->pos)
                            mc2::math::buildTranslation(localShapeOrigin, childChain[j]->currentAnimation->pos[frame]);		//SPECIAL.  ROOT HAS ITS OWN OFFSETS!
                        else
                            mc2::math::buildTranslation(localShapeOrigin, childChain[j]->node->myType->GetNodeCenter());

                        childChain[j]->localShapeToWorld = localShapeOrigin;

                        //------------------------------------------------------------------
                        //Then move the piece of the heirarchy into the frame of the parent
                        childChain[j]->shapeToWorld = mc2::math::multiplyAffine(childChain[j]->localShapeToWorld, shapeOrigin);

                        childChain[j]->worldToShape = glm::inverse(childChain[j]->shapeToWorld);
                        childChain[j]->calcedThisFrame = turn;
                    }
                    else
                    {
                        mc2::math::buildRotation(localShapeOrigin, mc2::math::Euler(0.0f,0.0f,0.0f));
                        mc2::math::buildTranslation(localShapeOrigin, childChain[j]->node->myType->GetNodeCenter());

                        childChain[j]->localShapeToWorld = localShapeOrigin;

                        childChain[j]->shapeToWorld = mc2::math::multiplyAffine(childChain[j]->localShapeToWorld, shapeOrigin);

                        childChain[j]->worldToShape = glm::inverse(childChain[j]->shapeToWorld);
                        childChain[j]->calcedThisFrame = turn;
                    }
                }
                else
                {
                    //----------------------------------------------------------------------
                    // Not Top O the Heirarchy.  Figure out matrix based on Animation data.
                    if (childChain[j]->currentAnimation)
                    {
                        //--------------------------------------
                        // Slerp between current and next frame
                        glm::quat slerpQuat;
                        slerpQuat.x = slerpQuat.y = slerpQuat.z = 0.0f;
                        slerpQuat.w = 1.0f;

                        // the shape's frame, within this node's track (remaster 53878137a)
                        const long frame = mslClampFrameIndex(fNum, childChain[j]->currentAnimation->numFrames);
                        if (childChain[j]->currentAnimation->quat)
                            slerpQuat = childChain[j]->currentAnimation->quat[frame];

                        //--------------------------------------
                        //First Apply Animation to this local piece of heirarchy.
                        // If piece had base rotation, apply it.  Otherwise, no.
                        glm::quat totalRotation = slerpQuat;
                        if ((childChain[j]->baseRotation.w == 1.0f) && 
                                (childChain[j]->baseRotation.x == 0.0f) &&
                                (childChain[j]->baseRotation.y == 0.0f) && 
                                (childChain[j]->baseRotation.z == 0.0f))
                        {
                        }
                        else
                        {
                            totalRotation = mc2::math::composeQuat(slerpQuat,childChain[j]->baseRotation);
                            mc2::math::normalizeQuat(totalRotation);
                        }

                        mc2::math::buildRotation(localShapeOrigin, totalRotation);

                        if (childChain[j]->currentAnimation->pos)
                            mc2::math::buildTranslation(localShapeOrigin, childChain[j]->currentAnimation->pos[frame]);
                        else
                            mc2::math::buildTranslation(localShapeOrigin, childChain[j]->node->myType->GetRelativeNodeCenter());

                        childChain[j]->localShapeToWorld = localShapeOrigin;

                        //------------------------------------------------------------------
                        //Then move the piece of the heirarchy into the frame of the parent
                        childChain[j]->localShapeToWorld = mc2::math::multiplyAffine(localShapeOrigin, childChain[j+1]->localShapeToWorld);

                        //------------------------------------------------------------------
                        // Then deal with global translation.
                        childChain[j]->shapeToWorld = mc2::math::multiplyAffine(childChain[j]->localShapeToWorld, shapeOrigin);

                        childChain[j]->worldToShape = glm::inverse(childChain[j]->shapeToWorld);
                        childChain[j]->calcedThisFrame = turn;
                    }
                    else
                    {
                        //--------------------------------------
                        // NO Animation if we are here.
                        //
                        // Apply Base Rotation.  If it is Zero, no problem!
                        glm::quat totalRotation = childChain[j]->baseRotation;
                        mc2::math::buildRotation(localShapeOrigin, totalRotation);
                        mc2::math::buildTranslation(localShapeOrigin, childChain[j]->node->myType->GetRelativeNodeCenter());

                        childChain[j]->localShapeToWorld = localShapeOrigin;

                        //------------------------------------------------------------------
                        //Then move the piece of the heirarchy into the frame of the parent
                        localShapeOrigin = childChain[j]->localShapeToWorld;
                        childChain[j]->localShapeToWorld = mc2::math::multiplyAffine(localShapeOrigin, childChain[j+1]->localShapeToWorld);

                        //------------------------------------------------------------------
                        // Then deal with global translation.
                        childChain[j]->shapeToWorld = mc2::math::multiplyAffine(childChain[j]->localShapeToWorld, shapeOrigin);

                        childChain[j]->worldToShape = glm::inverse(childChain[j]->shapeToWorld);
                        childChain[j]->calcedThisFrame = turn;
                    }
                }
            }
        }

        if (useFaceLighting || useVertexLighting)
        {
            //----------------------------------------------------
            // Setup Lighting here.
            if (Environment.Renderer != 3)
            {
                for (long iLight=0;iLight<TG_Shape::s_numLights;iLight++)
                {
                    if ((TG_Shape::s_listOfLights[iLight] != NULL) && (TG_Shape::s_listOfLights[iLight]->active))
                    {
                        switch (TG_Shape::s_listOfLights[iLight]->lightType)
                        {
                            case TG_LIGHT_AMBIENT:
                                {
                                    //No Setup needed for Ambient light
                                }
                                break;

                            case TG_LIGHT_INFINITE:
                                {
                                    if (TG_Shape::s_listOfLights[iLight] != NULL)
                                    {
                                        TG_Shape::s_lightToShape[iLight] = mc2::math::multiplyAffine(TG_Shape::s_listOfLights[iLight]->lightToWorld, listOfShapes[i].worldToShape);
                                        glm::vec3 uVec;
                                        uVec = mc2::math::localForwardInWorld(TG_Shape::s_lightToShape[iLight]);
                                        TG_Shape::s_lightDir[iLight] = uVec;

                                        if (listOfShapes[i].parentNode == NULL)
                                        {
                                            TG_Shape::s_rootLightDir[iLight] = TG_Shape::s_lightDir[iLight];
                                            //if (angles.yaw != 0.0f )
                                            //	RotateLight(TG_Shape::s_rootLightDir[iLight],-angles.yaw);
                                        }
                                    }
                                }
                                break;

                            case TG_LIGHT_INFINITEWITHFALLOFF:
                                {
                                    if (TG_Shape::s_listOfLights[iLight] != NULL)
                                    {
                                        TG_Shape::s_lightToShape[iLight] = mc2::math::multiplyAffine(TG_Shape::s_listOfLights[iLight]->lightToWorld, listOfShapes[i].worldToShape);
                                        glm::vec3 uVec;
                                        uVec = mc2::math::localForwardInWorld(TG_Shape::s_lightToShape[iLight]);
                                        TG_Shape::s_lightDir[iLight] = uVec;

                                        if (listOfShapes[i].parentNode == NULL)
                                        {
                                            TG_Shape::s_rootLightDir[iLight] = TG_Shape::s_lightDir[iLight];
                                        }
                                    }
                                }
                                break;

                            case TG_LIGHT_POINT:
                                {
                                    if (TG_Shape::s_listOfLights[iLight] != NULL)
                                    {
                                        glm::vec3 lightPos;
                                        lightPos = TG_Shape::s_listOfLights[iLight]->direction;

                                        glm::vec3 shapePosition;
                                        shapePosition = mc2::math::getTranslation(listOfShapes[i].shapeToWorld);

                                        shapePosition -= lightPos;
                                        shapePosition.y = 0.0f;
                                        TG_Shape::s_lightDir[iLight] = shapePosition;
                                        //if (angles.yaw != 0.0f )
                                        //	RotateLight(TG_Shape::s_lightDir[iLight],-angles.yaw);
                                    }

                                    if (listOfShapes[i].parentNode == NULL)
                                    {
                                        TG_Shape::s_rootLightDir[iLight] = TG_Shape::s_lightDir[iLight];
                                    }
                                }
                                break;

                            case TG_LIGHT_TERRAIN:
                                {
                                    if (TG_Shape::s_listOfLights[iLight] != NULL)
                                    {
                                        glm::vec3 lightPos;
                                        lightPos = TG_Shape::s_listOfLights[iLight]->direction;

                                        glm::vec3 shapePosition;
                                        shapePosition = mc2::math::getTranslation(listOfShapes[i].shapeToWorld);

                                        shapePosition -= lightPos;
                                        shapePosition.y = 0.0f;
                                        TG_Shape::s_lightDir[iLight] = shapePosition;
                                    }

                                    if (listOfShapes[i].parentNode == NULL)
                                    {
                                        TG_Shape::s_rootLightDir[iLight] = TG_Shape::s_lightDir[iLight];
                                    }
                                }
                                break;

                            case TG_LIGHT_SPOT:
                                {
                                    if (TG_Shape::s_listOfLights[iLight] != NULL)
                                    {
                                        glm::vec3 lightPos;
                                        lightPos = TG_Shape::s_listOfLights[iLight]->direction;

                                        glm::vec3 shapePosition;
                                        shapePosition = mc2::math::getTranslation(listOfShapes[i].shapeToWorld);

                                        shapePosition -= lightPos;
                                        shapePosition.y = 0.0f;
                                        TG_Shape::s_lightDir[iLight] = shapePosition;
                                        //if (angles.yaw != 0.0f )
                                        //	RotateLight(TG_Shape::s_lightDir[iLight],-angles.yaw);

                                        lightPos = TG_Shape::s_listOfLights[iLight]->spotDir;
                                        shapePosition = mc2::math::getTranslation(listOfShapes[i].shapeToWorld);

                                        shapePosition -= lightPos;
                                        shapePosition.y = 0.0f;
                                        TG_Shape::s_spotDir[iLight] = shapePosition;
                                        //if (angles.yaw != 0.0f )
                                        //	RotateLight(TG_Shape::s_spotDir[iLight],-angles.yaw);

                                        if (listOfShapes[i].parentNode == NULL)
                                        {
                                            TG_Shape::s_rootLightDir[iLight] = TG_Shape::s_spotDir[iLight];
                                        }
                                    }
                                }
                                break;
                        }
                    }
                }
            }
        }

        // a node that moved in its shape since the tick before (an animation
        // frame, a torso turn) is drawn between the two; the shape's scale
        // is on its vertices, so its matrices are rigid
        const TG_ShapeRec& rec = listOfShapes[i];
        if (blendsNodes && (rec.calcedThisFrame == turn) && (rec.drawPrevCalced == (turn - 1)) &&
            (rec.drawPrevLocal != rec.localShapeToWorld))
        {
            const glm::mat4 local = mc2::sim::blendNode(rec.drawPrevLocal, rec.localShapeToWorld, drawBlendAlpha);
            listOfShapes[i].drawToWorld = mc2::math::multiplyAffine(local, ownBlend ? ownBlend->drawOrigin : shapeOrigin);
            backFacePoint = mc2::math::transformPoint(camPosition, mc2::math::invertRigid(listOfShapes[i].drawToWorld));
        }
        else
        {
            listOfShapes[i].drawToWorld = blend ? mc2::math::multiplyAffine(listOfShapes[i].shapeToWorld, blend->offset) : listOfShapes[i].shapeToWorld;
            backFacePoint = mc2::math::transformPoint(camForNodes, listOfShapes[i].worldToShape);
        }
        shapeToClip = mc2::math::multiplyAffineFull(listOfShapes[i].drawToWorld, TG_Shape::s_worldToClip);

#ifdef LAB_ONLY
        x=GetCycles()-x;
        MCTimeAnimationandMatrix += x;
        x=GetCycles();
#endif

        listOfShapes[i].node->MultiTransformShape(&shapeToClip,&backFacePoint,listOfShapes[i].parentNode,isHudElement,alphaValue,isClamped,isMarker);

        if (useShadows && d_useShadows && !drawnModel)   // else the model casts it
        {
            listOfShapes[i].node->MultiTransformShadows(blend ? &blend->pos : &pos, &(listOfShapes[i].drawToWorld), blend ? blend->yaw : yawRotation);
        }

#ifdef LAB_ONLY
        x=GetCycles()-x;
        MCTimePerShapeTransform += x;
        x=GetCycles();
#endif
    }

#ifdef LAB_ONLY
    MCTimeTransformandLight = MCTimeAnimationandMatrix + MCTimePerShapeTransform;
#endif

    // the caller's list stays in effect for anything drawn after this shape
    TG_Shape::s_listOfLights = allLights;
    TG_Shape::s_numLights = numAllLights;
    gos_BenchStageStop(benchId);
    return(0);
}

//-------------------------------------------------------------------------------
//This function takes the current listOfVisibleFaces and draws them using
//gos_DrawTriangle.
void TG_MultiShape::Render (bool refreshTextures, float forceZ)
{
	if (TG_MultiShape* model = DrawnModel())
	{
		model->Render(refreshTextures,forceZ);
		return;
	}

	// on the mesh list since this game step's first pass
	const bool meshesRecorded = mcTextureManager->meshesRecorded() && TG_Shape::onMeshList(forceZ, isHudElement);

	for (long i=0;i<numTG_Shapes;i++)
	{
		if (listOfShapes[i].processMe && listOfShapes[i].node && !(meshesRecorded && listOfShapes[i].node->isGPUMesh()))
		{
			//-------------------------------------------------------
			// Only need to due for unique instance items like mechs
			if (refreshTextures)
			{
				for (long j=0;j<myMultiType->numTextures;j++)
				{
					listOfShapes[i].node->myType->SetTextureHandle(j,myMultiType->listOfTextures[j].mcTextureNodeIndex);
					listOfShapes[i].node->myType->SetTextureAlpha(j,myMultiType->listOfTextures[j].textureAlpha); 
				}
			}

			glm::mat4  shapeToClip;
			// where TransformMultiShape put it (drawn between ticks)
			shapeToClip = mc2::math::multiplyAffineFull(listOfShapes[i].drawToWorld, TG_Shape::s_worldToClip);
		
			listOfShapes[i].node->Render(forceZ,isHudElement,alphaValue,isClamped, &shapeToClip, &listOfShapes[i].drawToWorld, isMarker);
		}
	}
}	

//-------------------------------------------------------------------------------
//This function takes the current listOfVisibleFaces and draws them using
//gos_DrawTriangle.
void TG_MultiShape::RenderShadows (bool refreshTextures)
{
	if (drawnModel)		//made, and given the draw state, by TransformMultiShape
	{
		drawnModel->RenderShadows(refreshTextures);
		return;
	}

	long start = 0;
	for (long i=0;i<numTG_Shapes;i++)
	{
		if (listOfShapes[i].processMe && listOfShapes[i].node)
		{
			//-------------------------------------------------------
			// Only need to due for unique instance items like mechs
			if (refreshTextures)
			{
				for (long j=0;j<myMultiType->numTextures;j++)
				{
					listOfShapes[i].node->myType->SetTextureHandle(j,myMultiType->listOfTextures[j].mcTextureNodeIndex);
					listOfShapes[i].node->myType->SetTextureAlpha(j,myMultiType->listOfTextures[j].textureAlpha); 
				}
			}

			start = listOfShapes[i].node->RenderShadows(start);
		}
	}
}	

//-------------------------------------------------------------------------------
// This function takes the shape named nodeName and all of its children and stops processing
// them forever.  Since we can never re-attach a mech arm in the field, this is OK!
// However, should we want this functionality, it is easy to add!
void TG_MultiShape::StopUsing (const char *nodeName)
{
	//First, find all shapes which are children of nodeName, including nodeName!
	TG_ShapeRecPtr childChain[MAX_NODES];
	TG_ShapeRecPtr detachables[MAX_NODES];
	
	long curShape = 0;
	long i=0;
	for (i=0;i<numTG_Shapes;i++)
	{
		//----------------------------------------------
		long curChild = 0;
		childChain[curChild] = &listOfShapes[i];
		while (childChain[curChild]->parentNode)
		{
			curChild++;

			// parent links are model data: a cycle must not run past childChain
			// (remaster 14ddd4cf0)
			if (curChild >= MAX_NODES)
			{
				curChild = MAX_NODES - 1;
				break;
			}

			childChain[curChild] = childChain[curChild-1]->parentNode;
		}

		for (long j=curChild;j>=0;j--)
		{
			if (S_stricmp(childChain[j]->node->getNodeName(),nodeName) == 0)
			{
				detachables[curShape] = childChain[0];
				curShape++;
				break;
			}
		}	
	}
	
	//Then, mark all of the shapes found with a "don't process me" flag
	for (i=0;i<curShape;i++)
	{
		//Keep the joint_xUARM so that the shoulder sparks work.
		if (S_stricmp(detachables[i]->node->getNodeName(),nodeName) != 0)
			detachables[i]->processMe = false;
	}
}

//-------------------------------------------------------------------------------
// This function takes the shape named nodeName and all of its children, detaches them
// from the current heirarchy and stuffs them into a new MultiShape which it passes back
// Uses are endless but for now limited to blowing the arms off of the mechs!
TG_MultiShapePtr TG_MultiShape::Detach (const char *nodeName)
{
	//First, find all shapes which are children of nodeName, including nodeName!
	TG_ShapeRecPtr childChain[MAX_NODES];
	TG_ShapeRecPtr detachables[MAX_NODES];
	
	long curShape = 0;
	long i=0;
	for (i=0;i<numTG_Shapes;i++)
	{
		//----------------------------------------------
		long curChild = 0;
		childChain[curChild] = &listOfShapes[i];
		while (childChain[curChild]->parentNode)
		{
			curChild++;

			// parent links are model data: a cycle must not run past childChain
			// (remaster 14ddd4cf0)
			if (curChild >= MAX_NODES)
			{
				curChild = MAX_NODES - 1;
				break;
			}

			childChain[curChild] = childChain[curChild-1]->parentNode;
		}

		for (long j=curChild;j>=0;j--)
		{
			if (S_stricmp(childChain[j]->node->getNodeName(),nodeName) == 0)
			{
				detachables[curShape] = childChain[0];
				curShape++;
				break;
			}
		}	
	}
	
	if (!curShape)
		return NULL;

		//OK to return no shape now.
		//STOP(("Unable to detach %s from shape",nodeName));
		
	//Then, create a new TG_MultiShape and stuff it with the shapes found.
	TG_MultiShapePtr resultShape = new TG_MultiShape;
	resultShape->myMultiType = myMultiType;
	resultShape->numTG_Shapes = curShape;
	
	resultShape->listOfShapes = (TG_ShapeRecPtr)malloc(sizeof(TG_ShapeRec) * curShape);
	gosASSERT(resultShape->listOfShapes != NULL);

	memset(resultShape->listOfShapes,0,sizeof(TG_ShapeRec) * curShape);

	resultShape->frameNum = 0;
	
	for (i=0;i<curShape;i++)
	{
		resultShape->listOfShapes[i] = *detachables[i];
		
		if (S_stricmp(resultShape->listOfShapes[i].node->getNodeName(),nodeName) == 0)
			resultShape->listOfShapes[i].parentNode = NULL;		//Set new top O heirarchy.
		
		for (long j=0;j<numTG_Shapes;j++)
		{
			if (&listOfShapes[j] == detachables[i])
			{
				//Mark this shape as removable from the previous heirarchy
				listOfShapes[j].node = NULL;
				listOfShapes[j].parentNode = NULL;
			}
		}
	}

	//Rebuild resultShape parent node pointers!
	for (i=0;i<resultShape->numTG_Shapes;i++)
	{
		//----------------------------------------------------------------------------------
		// For each shape, look for another node whose NodeId matches this shape's parentId
		for (long j=0;j<resultShape->numTG_Shapes;j++)
		{
			if (strcmp(resultShape->listOfShapes[i].node->myType->getParentId(),resultShape->listOfShapes[j].node->myType->getNodeId()) == 0)
			{
				//-------------------------------
				// Found it!
				resultShape->listOfShapes[i].parentNode = &(resultShape->listOfShapes[j]);
				break;
			}
		}
	}
	
 	//-------------------------------------------------------------
	// Rebuild the currentShape heirarchy to reflect removed things
	TG_ShapeRecPtr newListOfShapes = (TG_ShapeRecPtr)malloc(sizeof(TG_ShapeRec) * (numTG_Shapes - curShape));
	gosASSERT(newListOfShapes != NULL);

	memset(newListOfShapes,0,sizeof(TG_ShapeRec) * (numTG_Shapes - curShape));
	
	long newShapeIndex = 0;
	for (i=0;i<numTG_Shapes;i++)
	{
		if (listOfShapes[i].node != NULL)
		{
			newListOfShapes[newShapeIndex] = listOfShapes[i];
			newShapeIndex++;
		}
	}

	//-------------------------------------------------------------
	// Move the new list over the old list.
	if (listOfShapes)
		free(listOfShapes);
	listOfShapes = newListOfShapes;
	
	numTG_Shapes -= curShape;

	//Rebuild parent node pointers!
	for (i=0;i<numTG_Shapes;i++)
	{
		//----------------------------------------------------------------------------------
		// For each shape, look for another node whose NodeId matches this shape's parentId
		for (long j=0;j<numTG_Shapes;j++)
		{
			if (strcmp(listOfShapes[i].node->myType->getParentId(),listOfShapes[j].node->myType->getNodeId()) == 0)
			{
				//-------------------------------
				// Found it!
				listOfShapes[i].parentNode = &(listOfShapes[j]);
				break;
			}
		}
	}

	return resultShape;
}

//-------------------------------------------------------------------------------
// Tells me if the passed in nodeName is a child of the parentName.
bool TG_MultiShape::isChildOf (const char *nodeName, const char* parentName)
{
	//First, find all shapes which are children of nodeName, including nodeName!
	TG_ShapeRecPtr childChain[MAX_NODES];
	TG_ShapeRecPtr detachables[MAX_NODES];
	
	long curShape = 0;
	long i=0;
	for (i=0;i<numTG_Shapes;i++)
	{
		//----------------------------------------------
		long curChild = 0;
		childChain[curChild] = &listOfShapes[i];
		while (childChain[curChild]->parentNode)
		{
			curChild++;

			// parent links are model data: a cycle must not run past childChain
			// (remaster 14ddd4cf0)
			if (curChild >= MAX_NODES)
			{
				curChild = MAX_NODES - 1;
				break;
			}

			childChain[curChild] = childChain[curChild-1]->parentNode;
		}

		for (long j=curChild;j>=0;j--)
		{
			if (S_stricmp(childChain[j]->node->getNodeName(),parentName) == 0)
			{
				detachables[curShape] = childChain[0];
				curShape++;
				break;
			}
		}	
	}
	
	if (!curShape)
		return false;
		
	for (i=0;i<curShape;i++)
	{
		if (S_stricmp(detachables[i]->node->getNodeName(), nodeName) == 0)
			return true;
	}
	
	return false;
}

//-------------------------------------------------------------------------------
// class TG_AnimateShape
//-------------------------------------------------------------------------------
void _TG_Animation::SaveBinaryCopy (File *binFile)
{
	if (S_stricmp(nodeId,"NONE") != 0)
	{
        // sebi: nodeId is not generally TG_NODE_ID bytes long
        char buf[TG_NODE_ID] = {0};
        strncpy(buf, nodeId, TG_NODE_ID);
		binFile->write((MemoryPtr)buf,TG_NODE_ID);	
		binFile->writeInt(-1);			//ShapeIds ALWAYS start with -1.  We will scan on frame 1 please!
		binFile->writeInt(numFrames);
		binFile->writeFloat(frameRate);
		binFile->writeFloat(tickRate);
		
		if (quat)
			binFile->writeInt(sizeof(glm::quat) * numFrames);
		else
			binFile->writeInt(0);
			
		if (pos)
			binFile->writeInt(sizeof(glm::vec3) * numFrames);
		else
			binFile->writeInt(0);
		
		if (quat)
			binFile->write((MemoryPtr)quat,sizeof(glm::quat) * numFrames);
			
		if (pos)
			binFile->write((MemoryPtr)pos,sizeof(glm::vec3) * numFrames);
	}
}

//-------------------------------------------------------------------------------
void _TG_Animation::LoadBinaryCopy (File *binFile)
{
	binFile->read((MemoryPtr)nodeId,TG_NODE_ID);	
	shapeId = binFile->readInt();
	numFrames = binFile->readInt();
	frameRate = binFile->readFloat();
	tickRate = binFile->readFloat();
	
	int quatRAM = binFile->readInt();
	int posRAM = binFile->readInt();		
	
	if (quatRAM > 0)
	{
		// The byte count and the frame count are separate fields of the .agl:
		// allocate for the larger, so the read cannot pass the end.
		size_t quatSize = sizeof(glm::quat) * numFrames;
		if ((size_t)quatRAM > quatSize)
			quatSize = (size_t)quatRAM;
		quat = (glm::quat *)malloc(quatSize);
		binFile->read((MemoryPtr)quat,quatRAM);	
	}
	else
		quat = NULL;
		
	if (posRAM > 0)
	{
		// The byte count and the frame count are separate fields of the .agl:
		// allocate for the larger, so the read cannot pass the end.
		size_t posSize = sizeof(glm::vec3) * numFrames;
		if ((size_t)posRAM > posSize)
			posSize = (size_t)posRAM;
		pos = (glm::vec3 *)malloc(posSize);
		binFile->read((MemoryPtr)pos,posRAM);	
	}
	else
		pos = NULL;
}

//-------------------------------------------------------------------------------
long TG_AnimateShape::LoadBinaryCopy (const char *fileName)
{
	File binFile;
	long result = binFile.open(fileName);
	if (result != NO_ERR)
		return -1;
		
	int animFileVersion = binFile.readInt();
	if (animFileVersion == CURRENT_ANIM_VERSION)
	{
		count = binFile.readInt();
		
		if (count)
		{
			listOfAnimation = (TG_AnimationPtr)malloc(sizeof(TG_Animation) * count);
			gosASSERT(listOfAnimation != NULL);
 			
			for (long i=0;i<count;i++)
				listOfAnimation[i].LoadBinaryCopy(&binFile);
		}
		else
			listOfAnimation = NULL;
	}
	else
	{
		return -1;
	}
	
	return 0;
}

//-------------------------------------------------------------------------------
void TG_AnimateShape::SaveBinaryCopy (const char *fileName, const char *sourceName)
{
	File binFile;
	binFile.create(gos_CachePathBeside(fileName,sourceName).c_str());	// with mods, beside its source (gos_mods.h)
	
	binFile.writeInt(CURRENT_ANIM_VERSION);
	
	//ListOfAnimations
	actualCount = 0;
	if (count)
	{
 		for (long i=0;i<count;i++)
		{
			if (S_stricmp(listOfAnimation[i].nodeId,"NONE") != 0)
				actualCount++;
		}
	}

	binFile.writeInt(actualCount);

	//ListOfAnimations
	if (count)
	{
 		for (long i=0;i<count;i++)
			listOfAnimation[i].SaveBinaryCopy(&binFile);
	}
}

//-------------------------------------------------------------------------------
//This function frees all of the RAM allocated by this class and resets vars to initial state.
void TG_AnimateShape::destroy (void)
{
	if (listOfAnimation)
	{
		for ( int i = 0; i < count; ++i )
		{
			free(listOfAnimation[i].pos );
			listOfAnimation[i].pos = NULL;

			free(listOfAnimation[i].quat );
			listOfAnimation[i].quat = NULL;
		}

		if (listOfAnimation)
			free(listOfAnimation);
			
		listOfAnimation = NULL;
	}
}	

FilePtr tglLogFile = (FilePtr)NULL;

//-------------------------------------------------------------------------------
//This function loads the animation data contained in the file passed in.
//It sets up a pointer to the multi-shape so that animation data for each
//Node in the Multi-Shape can be loaded.
//It mallocs memory.
long TG_AnimateShape::LoadTGMultiShapeAnimationFromASE (const char *fileName, TG_TypeMultiShapePtr shape, bool skipIfBinary, bool forceMakeBinary)
{
	//------------------------------------------------------
	// New!  Checks for Binary file to load instead.
	//
	// If Binary is older or equal to ASE, re-parses ASE and
	// saves binary.
	//
	// If Binary does not exist, does the above, too!
	// 
	// If Binary exists and is newer, just loads that.
	// MUCH FASTER!
	//
	bool makeBinary = false;

	// Only the name is used; _splitpath wrote a long data path past it.
	char name[MAX_PATH];
	splitPathName(fileName,name,sizeof(name));

	FullPathFileName binaryFileName;
	binaryFileName.init(tglPath,name,".agl");

	if( !forceMakeBinary )
	{
		// the one in the higher layer; in one layer the ASE, always
		if (fileRank(static_cast<const char*>(binaryFileName)) > fileRank(fileName))
		{
			File binFile;
			
			long result = binFile.open(binaryFileName);
			if (result != NO_ERR)
			{
				makeBinary = true;
			}
			else
			{
				int versionId = binFile.readInt();
				if (versionId != CURRENT_ANIM_VERSION)
					makeBinary = true;
			}
		}
		else
		{
			makeBinary = true;
		}
	}
	else
	{
		makeBinary = true;
	}

	if (!makeBinary)
	{
		if (!skipIfBinary)
			return (LoadBinaryCopy(binaryFileName));
		else
			return 0;
	}
	else
	{
		//-----------------------------------------------------
		// Fully loads and parses an ASE File.  These files are
		// output by 3D Studio MAX's ASCII Scene Exporter.
		//
		shapeIdsSet = false;
	
		//------------------------------------------
		// Check if exists 
		if (!gos_FileExists(fileName))
			return(-1);
		
		long aseFileSize = gos_FileSize(fileName);
	
		//---------------------------------------
		// Create Buffer to read entire file into
		BYTE *aseContents = (BYTE *)malloc(aseFileSize+1);
		gosASSERT(aseContents != NULL);
	
		//---------------------------------------
		// Open File and read it and close it
		HGOSFILE aseFile;
		gos_OpenFile(&aseFile,fileName,READONLY);
	
	#ifdef _DEBUG
		long dataRead = 
	#endif
		gos_ReadFile(aseFile,aseContents,aseFileSize);
		gosASSERT(dataRead == aseFileSize);
	
		gos_CloseFile(aseFile);
	
		aseContents[aseFileSize] = 0;
	
		//----------------------------------------
		// Check for valid ASE Header data.
		if (S_strnicmp(ASE_HEADER,(char *)aseContents,strlen(ASE_HEADER)) != 0)
			return(-1);
	
		//------------------------------------------
		// Get first frame of animation from header
		long firstFrame, lastFrame;
		char *frameId = strstr((char *)aseContents,ASE_ANIM_FIRST_FRAME);
		gosASSERT(frameId != NULL);
		frameId += strlen(ASE_ANIM_FIRST_FRAME)+1;
	
		char numData[512];
		GetNumberData(frameId,numData);
		firstFrame = atol(numData);
	
		frameId = strstr((char *)aseContents,ASE_ANIM_LAST_FRAME);
		gosASSERT(frameId != NULL);
	
		frameId += strlen(ASE_ANIM_LAST_FRAME)+1;
	
		GetNumberData(frameId,numData);
		lastFrame = atol(numData);
	
		//gosASSERT(firstFrame == 0);
		gosASSERT(firstFrame <= lastFrame);
	
		//if (firstFrame == lastFrame)
			//No Animation data at all. Possible?
	
		long numFrames = (lastFrame - firstFrame) + 1;
	
		frameId = strstr((char *)aseContents,ASE_ANIM_FRAME_SPEED);
		gosASSERT(frameId != NULL);
	
		frameId += strlen(ASE_ANIM_FRAME_SPEED)+1;
	
		GetNumberData(frameId,numData);
		float frameRate = (float)atof(numData);
	
		frameId = strstr((char *)aseContents,ASE_ANIM_TICKS_FRAME);
		gosASSERT(frameId != NULL);
	
		frameId += strlen(ASE_ANIM_TICKS_FRAME)+1;
	
		GetNumberData(frameId,numData);
		float tickRate = (float)atof(numData);
	
		//----------------------------------------------------------------------------
		// For each TG_Shape in MultiShape passed in, find any and all animation Data
		count = shape->GetNumShapes();
		listOfAnimation = (TG_AnimationPtr)malloc(sizeof(TG_Animation) * shape->GetNumShapes());
		gosASSERT(listOfAnimation != NULL);
	
		//----------------------------------------------------------------------------
		// Scan the Nodes.
		actualCount = 0;
		bool countUp = false;
		for (long i=0;i<count;i++)
		{
			char *nodeId = shape->GetNodeId(i);
			gosASSERT(nodeId != NULL);
		
			char *animScan = (char *)aseContents;
			animScan = strstr(animScan,ASE_ANIMATION);
	
			char nodeName[512];
			sprintf(nodeName,"*NODE_NAME \"%s\"",nodeId);
			while (animScan != NULL)
			{
				animScan += strlen(ASE_ANIMATION)+1;
	
				//------------------------------------------------------
				// We found a TM_ANIMATION Section.
				// Check if the VERY NEXT LINE is the correct NodeName
				char nextLine[1024];
				GetNextLine(animScan,nextLine);
	
				if (strstr(nextLine,nodeName) == NULL)
				{
					animScan = strstr(animScan,ASE_ANIMATION);
				}
				else
				{
					animScan += strlen(nodeName)+1;
					break;
				}
			}
	
			if (animScan == NULL)
			{
				//No Animation Data for this Node.
				strcpy(listOfAnimation[i].nodeId,"NONE");
				listOfAnimation[i].numFrames = numFrames;
				listOfAnimation[i].frameRate = frameRate;
				listOfAnimation[i].tickRate = tickRate;
				listOfAnimation[i].quat = NULL;
				listOfAnimation[i].pos = NULL;
				listOfAnimation[i].shapeId = 0xffffffff;
			}
			else
			{
				//Start with No Animation Data for this Node.
				strcpy(listOfAnimation[i].nodeId,"NONE");
				listOfAnimation[i].numFrames = numFrames;
				listOfAnimation[i].frameRate = frameRate;
				listOfAnimation[i].tickRate = tickRate;
				listOfAnimation[i].quat = NULL;
				listOfAnimation[i].pos = NULL;
				listOfAnimation[i].shapeId = 0xffffffff;

				//---------------------------------
				// Check for positional data first!
				char* scanStart = animScan;
	
				char numData[512];
				char nextLine[1024];
				float timeStamp = firstFrame * tickRate;
	
				//----------------------------------------------------
				// Then the very NEXT LINE most be POS_TRACK data OR
				// there is ONLY rotational Data for this node.
				GetNextLine(animScan,nextLine);
				if (strstr(nextLine,ASE_ANIM_POS_HEADER) != NULL)
				{
					animScan = strstr(animScan,ASE_ANIM_POS_HEADER);
					if (animScan)
					{
						countUp = true;
						actualCount++;
						animScan += strlen(ASE_ANIM_POS_HEADER);
		
						//-----------------------------------------------------------
						// We have positional data at least.  Store everything off.
						listOfAnimation[i].pos = (glm::vec3 *)malloc(sizeof(glm::vec3) * numFrames);
		
						strcpy(listOfAnimation[i].nodeId,nodeId);
						listOfAnimation[i].numFrames = numFrames;
						listOfAnimation[i].frameRate = frameRate;
						listOfAnimation[i].tickRate = tickRate;
						listOfAnimation[i].shapeId = 0xffffffff;
		
						glm::vec3 thisOffset = shape->GetNodeCenter(i);
		
						char LineData[1024];
						GetNextLine(animScan,LineData);
						animScan += strlen(LineData)+1;
		
						for (long j=0;j<listOfAnimation[i].numFrames;j++)
						{
							char *scanData;
							sprintf(nodeName,"%s %d",ASE_ANIM_POS_SAMPLE,(int)timeStamp);
							scanData = strstr(LineData,nodeName);
		
							if (scanData)
							{
								scanData += strlen(nodeName)+1;
		
								GetNumberData(scanData,numData);
								thisOffset.x = -(float)atof(numData);
								scanData += strlen(numData)+1;
		
								GetNumberData(scanData,numData);
								thisOffset.z = (float)atof(numData);
								scanData += strlen(numData)+1;
		
								GetNumberData(scanData,numData);
								thisOffset.y = (float)atof(numData);
								scanData += strlen(numData)+1;
		
								GetNextLine(animScan,LineData);
								animScan += strlen(LineData)+1;
							}
							else
							{
								//Otherwise Node Center did not move.  Use last Node Center
							}
		
							listOfAnimation[i].pos[j] = thisOffset;
							timeStamp += tickRate;
						}
					}
				}
											   
				//-------------------------------------------------------------
				// Check for rotational data. Again, use nextLine.
				
				//----------------------------------------------------
				// Then the very NEXT LINE most be POS_TRACK data OR
				// there is ONLY rotational Data for this node.
				GetNextLine(animScan,nextLine);
				if (strstr(nextLine,ASE_ANIM_ROT_HEADER) != NULL)
				{
					animScan = scanStart;
					timeStamp = firstFrame * tickRate;
		
					animScan = strstr(animScan,ASE_ANIM_ROT_HEADER);
		
					if (animScan)
					{
						countUp = true;
						actualCount++;
						animScan += strlen(ASE_ANIM_ROT_HEADER);
		
						//-----------------------------------------------------------
						// We have rotational data at least.  Store everything off.
						listOfAnimation[i].quat = (glm::quat *)malloc(sizeof(glm::quat) * numFrames);
						gosASSERT(listOfAnimation[i].quat != NULL);
		
						//-------------------------------------------
						// Setup basic variables.  May do this twice.
						strcpy(listOfAnimation[i].nodeId,nodeId);
						listOfAnimation[i].numFrames = numFrames;
						listOfAnimation[i].frameRate = frameRate;
						listOfAnimation[i].tickRate = tickRate;
		
						char LineData[1024];
						GetNextLine(animScan,LineData);
						animScan += strlen(LineData)+1;
			
						for (long j=0;j<listOfAnimation[i].numFrames;j++)
						{
							char *scanData;
							sprintf(nodeName,"%s %d",ASE_ANIM_ROT_SAMPLE,(int)timeStamp);
							scanData = strstr(LineData,nodeName);
		
							glm::quat thisFrame;
	
							float b=0.0f,c=0.0f,d=0.0f,phi=0.0f;
		
							if (scanData)
							{
								scanData += strlen(nodeName)+1;
		
								GetNumberData(scanData,numData);
								b = (float)atof(numData);
								scanData += strlen(numData)+1;
		
								GetNumberData(scanData,numData);
								c = (float)atof(numData);
								scanData += strlen(numData)+1;
		
								GetNumberData(scanData,numData);
								d = (float)atof(numData);
								scanData += strlen(numData)+1;
		
								GetNumberData(scanData,numData);
								phi = (float)atof(numData);
		
								GetNextLine(animScan,LineData);
								animScan += strlen(LineData)+1;
			
								//--------------------------------------------
								// MAX Writes out Quaternions as Angle, Axis.
								// Must Convert to real quaternion here.
								thisFrame.w = (float)cos(phi / 2.0f);
								thisFrame.x = b * (float)sin(phi / 2.0f);
								thisFrame.y = d * (float)sin(-phi / 2.0f);
								thisFrame.z = c * (float)sin(-phi / 2.0f);
							}
							else
							{
								//Otherwise rotation is 0.
								thisFrame.w = 1.0f;
								thisFrame.x = 0.0f;
								thisFrame.y = 0.0f;
								thisFrame.z = 0.0f;
							}
		
							if (!j)
							{
								mc2::math::normalizeQuat(thisFrame);
								listOfAnimation[i].quat[j] = thisFrame;
							}
							else
							{
								mc2::math::normalizeQuat(thisFrame);
								listOfAnimation[i].quat[j] = mc2::math::composeQuat(listOfAnimation[i].quat[j-1],thisFrame);
								mc2::math::normalizeQuat(listOfAnimation[i].quat[j]);
							}
		
							timeStamp += tickRate;
						}
					}
				}
				
				countUp = false;
			}
		}
	
		free(aseContents);
		aseContents = NULL;
		
		SaveBinaryCopy(binaryFileName,fileName);
	}

	return(0);
}	

//-------------------------------------------------------------------------------
//This function copies the pointers to the animation data in this class to the
//TG_MultiShape being drawn.  Nothing else happens.
void TG_AnimateShape::SetAnimationState (TG_MultiShapePtr shape)
{
	long i=0;
	shape->ClearAnimation();

	if (!shapeIdsSet)
	{
		for (long j=0;j<count;j++)
		{
			bool foundNode = false;
			for (i=0;i<shape->GetNumShapes();i++)
			{
				if (S_stricmp(listOfAnimation[j].nodeId,shape->GetNodeId(i)) == 0)
				{
					shape->SetCurrentAnimation(i,&listOfAnimation[j]);
					listOfAnimation[j].shapeId = i;
					foundNode = true;
					break;
				}
			}

			if (!foundNode)
				listOfAnimation[j].shapeId = -1;	//This node is missing.  Probably an arm off!
		}
		
		shapeIdsSet = true;
	}
	else
	{
		for (long j=0;j<count;j++)
		{
			if (listOfAnimation[j].shapeId != 0xffffffff)
				shape->SetCurrentAnimation(listOfAnimation[j].shapeId,&listOfAnimation[j]);
		}
	}
}	

//-------------------------------------------------------------------------------
