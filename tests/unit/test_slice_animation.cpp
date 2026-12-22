// tests/unit/test_slice_animation.cpp
//
// An animation's binary (.agl) is made from its .ase and the model it is loaded
// for: the nodes to look for, and where one stands until its first sample. So
// one written for a mod's model must never be read for another
// (mclib/msl.cpp, compiled from a source slice).

#include "doctest.h"

#include "cident.h"
#include "file.h"
#include "gos_mods.h"
#include "math/mc2_xform.h"
#include "mod_scratch.h"
#include "msl_text.h"
#include "paths.h"
#include "platform_str.h"
#include "toolos.hpp"
#include "utils/str_bounded.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using mod_scratch::Scratch;
using mod_scratch::useMod;
using mod_scratch::write;

namespace
{

// what the slice uses of tgl.h and msl.h

#define TG_NODE_ID 25
#define CURRENT_ANIM_VERSION 0xBADDECAF
#define ASE_HEADER "*3DSMAX_ASCIIEXPORT\t200"
#define ASE_ANIMATION "*TM_ANIMATION {"
#define ASE_ANIM_ROT_HEADER "*CONTROL_ROT_TRACK {"
#define ASE_ANIM_ROT_SAMPLE "*CONTROL_ROT_SAMPLE"
#define ASE_ANIM_POS_HEADER "*CONTROL_POS_TRACK {"
#define ASE_ANIM_POS_SAMPLE "*CONTROL_POS_SAMPLE"
#define ASE_ANIM_FIRST_FRAME "*SCENE_FIRSTFRAME"
#define ASE_ANIM_LAST_FRAME "*SCENE_LASTFRAME"
#define ASE_ANIM_FRAME_SPEED "*SCENE_FRAMESPEED"
#define ASE_ANIM_TICKS_FRAME "*SCENE_TICKSPERFRAME"

struct _TG_Animation
{
	char nodeId[TG_NODE_ID];
	DWORD shapeId;
	DWORD numFrames;
	float frameRate;
	float tickRate;
	glm::quat* quat;
	glm::vec3* pos;

	void SaveBinaryCopy(File* binFile);
	void LoadBinaryCopy(File* binFile);
};
typedef _TG_Animation TG_Animation;
typedef TG_Animation* TG_AnimationPtr;

struct Node
{
	std::string name;
	glm::vec3 center;
};

struct TG_TypeMultiShape
{
	std::vector<Node> nodes;
	long GetNumShapes() const { return static_cast<long>(nodes.size()); }
	char* GetNodeId(long i) { return nodes[i].name.data(); }
	glm::vec3 GetNodeCenter(long i) const { return nodes[i].center; }
};
typedef TG_TypeMultiShape* TG_TypeMultiShapePtr;

struct TG_AnimateShape
{
	TG_AnimationPtr listOfAnimation = nullptr;
	int count = 0;
	int actualCount = 0;
	bool shapeIdsSet = false;

	~TG_AnimateShape() { destroy(); }
	long LoadBinaryCopy(const char* fileName);
	void SaveBinaryCopy(const char* fileName, const char* sourceName);
	void destroy(void);
	long LoadTGMultiShapeAnimationFromASE(const char* fileName, TG_TypeMultiShapePtr shape, bool skipIfBinary = false,
	                                      bool forceMakeBinary = false);
};

void GetNextLine(char* rawData, char* result)
{
	mslNextLineAfterFirstNewline(rawData, result);
}

// 2001 code under the strict warnings of a test
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-variable"
#ifndef __clang__
#pragma GCC diagnostic ignored "-Wstringop-truncation"
#endif
#endif
#include "ase_number.inc"
#include "animation_load.inc"
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

const std::string kFolder = "animtest/";

// the game's shape folder, pointed at the scratch
struct ShapeFolder
{
	ShapeFolder() : saved(tglPath) { std::strcpy(tglPath, kFolder.c_str()); }
	~ShapeFolder() { std::strcpy(tglPath, saved.c_str()); }
	ShapeFolder(const ShapeFolder&) = delete;
	ShapeFolder& operator=(const ShapeFolder&) = delete;
	std::string saved;
};

// Three frames. The arm has no sample for the first, so there it is where the
// model has it; the torso only turns.
std::string animation(const std::string& height)
{
	return "*3DSMAX_ASCIIEXPORT\t200\r\n*SCENE {\r\n\t*SCENE_FIRSTFRAME 0\r\n\t*SCENE_LASTFRAME 2\r\n"
	       "\t*SCENE_FRAMESPEED 30\r\n\t*SCENE_TICKSPERFRAME 160\r\n}\r\n"
	       "\t*TM_ANIMATION {\r\n\t\t*NODE_NAME \"arm\"\r\n\t\t*CONTROL_POS_TRACK {\r\n"
	       "\t\t\t*CONTROL_POS_SAMPLE 160\t1.0\t2.0\t" + height + "\r\n"
	       "\t\t\t*CONTROL_POS_SAMPLE 320\t4.0\t5.0\t6.0\r\n\t\t}\r\n\t}\r\n"
	       "\t*TM_ANIMATION {\r\n\t\t*NODE_NAME \"torso\"\r\n\t\t*CONTROL_ROT_TRACK {\r\n"
	       "\t\t\t*CONTROL_ROT_SAMPLE 160\t0.0\t0.0\t1.0\t0.5\r\n\t\t}\r\n\t}\r\n";
}

// The movement a model gets, by node as SetAnimationState matches them: every
// frame's numbers, as text.
using Movement = std::map<std::string, std::string>;

Movement load(TG_TypeMultiShape model)
{
	TG_AnimateShape shape;
	REQUIRE(shape.LoadTGMultiShapeAnimationFromASE((kFolder + "walk.ase").c_str(), &model) == 0);
	Movement movement;
	for (int i = 0; i < shape.count; i++)
	{
		const TG_Animation& node = shape.listOfAnimation[i];
		if (std::strcmp(node.nodeId, "NONE") == 0)
			continue;
		std::string& text = movement[node.nodeId];
		text = std::to_string(node.numFrames) + " at " + std::to_string(node.frameRate);
		for (DWORD f = 0; node.pos && (f < node.numFrames); f++)
			text += " p" + std::to_string(node.pos[f].x) + "," + std::to_string(node.pos[f].y) + "," + std::to_string(node.pos[f].z);
		for (DWORD f = 0; node.quat && (f < node.numFrames); f++)
			text += " q" + std::to_string(node.quat[f].w) + "," + std::to_string(node.quat[f].y);
	}
	return movement;
}

std::string bytesOf(const fs::path& path)
{
	std::ifstream in(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(in), {});
}

const TG_TypeMultiShape kStockModel = { { { "torso", glm::vec3(0.0f) }, { "arm", glm::vec3(10.0f, 0.0f, 0.0f) } } };
const TG_TypeMultiShape kModModel = { { { "arm", glm::vec3(77.0f, 0.0f, 0.0f) }, { "cannon", glm::vec3(1.0f) } } };

} // namespace

TEST_SUITE("SliceAnimation")
{

TEST_CASE("a binary made for one model is not read for another")
{
	if (mod_scratch::runHasMods())
		return;
	const Scratch scratch(kFolder, { "animtop", "animlow" });
	const ShapeFolder folder;
	const fs::path stockAse = kFolder + "walk.ase", stockAgl = kFolder + "walk.agl";
	const fs::path modAse = fs::path("mods/animtop") / stockAse, modAgl = fs::path("mods/animtop") / stockAgl;

	write(stockAse, animation("3.0"), 48);
	const Movement stock = load(kStockModel);           // cold
	const std::string stockBinary = bytesOf(stockAgl);
	REQUIRE(stock.size() == 2);
	REQUIRE_FALSE(stockBinary.empty());
	CHECK(load(kStockModel) == stock);                  // warm

	// a mod's model with the game's animation: two models share it
	useMod("animtop", "animlow");
	const Movement modModel = load(kModModel);
	REQUIRE(modModel.size() == 1);
	CHECK(modModel.at("arm") != stock.at("arm"));
	CHECK(bytesOf(stockAgl) != stockBinary);            // written beside its source, for this model
	CHECK(load(kStockModel) == stock);
	CHECK(load(kModModel) == modModel);
	CHECK_FALSE(fs::exists(modAgl));

	// the reverse: the game's model with a mod's animation
	write(modAse, animation("30.0"), 48);
	const Movement modWalk = load(kStockModel);
	CHECK(modWalk.at("arm") != stock.at("arm"));
	CHECK(load(kModModel) != modModel);
	CHECK(load(kStockModel) == modWalk);
	CHECK(fs::exists(modAgl));

	// back to stock, over the binary the mod's model left in the game folder
	char prog[] = "mc2";
	char* argv[] = { prog };
	REQUIRE(gos_ModsInit(1, argv));
	CHECK(load(kStockModel) == stock);
	CHECK(bytesOf(stockAgl) == stockBinary);
}

TEST_CASE("the animation is made again at every load while its source is there")
{
	if (mod_scratch::runHasMods())
		return;
	const Scratch scratch(kFolder, { "animtop" });
	const ShapeFolder folder;
	write(kFolder + "walk.ase", animation("3.0"), 48);
	const Movement stock = load(kStockModel);
	write(kFolder + "walk.agl", "not a binary");        // newer than its source, and not read
	CHECK(load(kStockModel) == stock);

	// a mod that ships only the binary: read as it is, whatever is below it
	fs::create_directories(fs::path("mods/animtop") / kFolder);
	fs::copy_file(kFolder + "walk.agl", fs::path("mods/animtop") / kFolder / "walk.agl");
	write(kFolder + "walk.ase", animation("30.0"));
	useMod("animtop");
	CHECK(load(kStockModel) == stock);
	CHECK(load(kModModel) == stock);
}

} // TEST_SUITE("SliceAnimation")
