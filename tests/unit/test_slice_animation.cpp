// tests/unit/test_slice_animation.cpp
//
// An animation's binary (.agl) is made from its .ase and the model it is loaded
// for: the nodes to look for, and where one stands until its first sample. So
// one written for a mod's model must never be read for another
// (mclib/msl.cpp, compiled from a source slice in ase_shim.cpp).

#include "doctest.h"

#include "ase_peek.h"
#include "mod_scratch.h"
#include "paths.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

namespace fs = std::filesystem;
using mod_scratch::Scratch;
using mod_scratch::useMod;
using mod_scratch::write;

namespace
{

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

// A model is the text of its nodes.
Movement load(const std::string& modelText)
{
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(modelText, "model.ase"));
	ase_peek::Movement shape;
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

std::string node(const std::string& name, const std::string& place)
{
	return "*HELPEROBJECT {\n\t*NODE_NAME \"" + name + "\"\n\t*TM_POS " + place + "\n}\n";
}

const std::string kMaterial = "*MATERIAL_COUNT 1\n*MATERIAL_CLASS \"Standard\"\n*BITMAP \"a.tga\"\n";
const std::string kStockModel = kMaterial + node("torso", "0.0 0.0 0.0") + node("arm", "10.0 0.0 0.0");
const std::string kModModel = kMaterial + node("arm", "77.0 0.0 0.0") + node("cannon", "1.0 1.0 1.0");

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
	mod_scratch::useNoMod();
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
