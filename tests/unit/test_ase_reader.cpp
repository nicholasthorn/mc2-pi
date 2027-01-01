// tests/unit/test_ase_reader.cpp
//
// Models and animations from 3D Studio MAX's text (mclib/tgl_parse.cpp and
// ase_reader.h). The 2001 reader took a file to be whole: a mod's model that
// was cut short, or lacked one key, crashed the game.

#include "doctest.h"

#include "ase_peek.h"
#include "ase_reader.h"
#include "mc2format.h"

#include <climits>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace
{

// A seed of the fuzz target (fuzz/make_ase_seeds.py).
std::string seed(const std::string& name)
{
	std::ifstream in(std::string(MC2_TEST_FIXTURE_DIR) + "/fuzz_corpus/ase/" + name, std::ios::binary);
	REQUIRE(in);
	return std::string(std::istreambuf_iterator<char>(in), {});
}

// (the engine has no == for a vector)
bool same(const glm::vec3& a, const glm::vec3& b)
{
	return a.x == b.x && a.y == b.y && a.z == b.z;
}

std::string replaced(std::string text, const std::string& from, const std::string& to)
{
	const size_t at = text.find(from);
	REQUIRE(at != std::string::npos);
	return text.replace(at, from.size(), to);
}

std::string withoutAny(std::string text, const std::string& key)
{
	REQUIRE(text.find(key) != std::string::npos);
	for (size_t at; (at = text.find(key)) != std::string::npos;)
		text.replace(at, key.size(), "*GONE ");
	return text;
}

bool loads(std::string_view text)
{
	// not terminated: ASan sees a read past the end
	const std::vector<char> exact(text.begin(), text.end());
	ase_peek::Model model;
	const bool loaded = model.ParseASEText({ exact.data(), exact.size() }, "test.ase");
	if (!loaded)
	{
		model.destroy();
		CHECK(model.GetNumShapes() == 0);
	}
	return loaded;
}

bool moves(const std::string& text)
{
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(seed("two-materials.ase"), "test.ase"));
	ase_peek::Movement movement;
	const bool loaded = movement.ParseASEText(text, "test.ase", &model);
	if (!loaded)
	{
		movement.destroy();
		CHECK(movement.count == 0);
		CHECK(movement.GetNumFrames() == 0);
	}
	return loaded;
}

} // namespace

TEST_SUITE("AseReader")
{

TEST_CASE("a number is read up to the end of the text and no further")
{
	const std::string_view text = "\t-12.5 7 8";
	ase::Reader at(text.substr(0, text.size() - 2));
	CHECK(at.real() == -12.5f);
	CHECK(at.whole() == 7);
	CHECK_FALSE(at.whole());
	CHECK_FALSE(at.real());

	ase::Reader nowhere = at.after("key");              // not found
	CHECK_FALSE(static_cast<bool>(nowhere));
	CHECK_FALSE(nowhere.real());
	CHECK_FALSE(static_cast<bool>(nowhere.after("7")));
	nowhere.skip(4);
	CHECK(nowhere.name().empty());
}

TEST_CASE("a number too large for its type")
{
	const std::string digits(400, '9');
	ase::Reader at(digits);
	CHECK_FALSE(at.real());
	CHECK(at.rest().empty());
	CHECK(ase::Reader(" 99999999999999999999").whole() == INT_MAX);
	CHECK(ase::Reader("-99999999999999999999").whole() == INT_MIN);
}

TEST_CASE("a name or a word is what is there, and is cut to its buffer")
{
	CHECK(ase::Reader(" \"warehouse\" \"b\"").name() == "warehouse");
	CHECK(ase::Reader(" \"ab").name() == "ab");         // no closing quote
	CHECK(ase::Reader(" none").name().empty());
	CHECK(ase::Reader(" \"Standard\"").word() == "Standard");
	CHECK(ase::Reader("[_^ 12 joint_a1").word() == "joint_a");
	CHECK(ase::Reader(" 12").word().empty());

	char name[6];
	ase::copyName(name, "warehouse");
	CHECK(std::strcmp(name, "wareh") == 0);
	ase::copyName(name, "");
	CHECK(name[0] == '\0');
}

TEST_CASE("the line after this one")
{
	CHECK(ase::Reader("*NODE_NAME\n*NODE_PARENT\n*TM").nextLine() == "*NODE_PARENT");
	CHECK(ase::Reader("head\ntail").nextLine() == "tail");
	CHECK(ase::Reader("no newline here").nextLine().empty());
}

TEST_CASE("a whole model")
{
	std::string text = seed("two-materials.ase");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));

	// the helpers handle_hip and World are left out
	REQUIRE(model.numTG_TypeShapes == 2);
	TG_TypeNode& joint = *model.listOfTypeShapes[0];
	TG_TypeNode& body = *model.listOfTypeShapes[1];
	CHECK(std::strcmp(joint.getNodeId(), "joint_hip") == 0);
	CHECK(std::strcmp(joint.getParentId(), "None") == 0);
	CHECK(std::strcmp(body.getNodeId(), "body") == 0);
	CHECK(std::strcmp(body.getParentId(), "joint_hip") == 0);

	// MAX's x, y, z are the engine's -x, z, y
	CHECK(same(body.GetNodeCenter(), glm::vec3(-3.0f, 5.0f, 4.0f)));
	CHECK(same(body.GetRelativeNodeCenter(), glm::vec3(-3.0f, 3.0f, 4.0f)));

	// each texture, then each one's shadow
	REQUIRE(model.numTextures == 4);
	CHECK(std::strcmp(model.listOfTextures[1].textureName, "\\\\art\\glass.tga") == 0);
	CHECK(std::strcmp(model.listOfTextures[3].textureName, "\\\\art\\glassX.tga") == 0);
	CHECK_FALSE(model.listOfTextures[1].textureAlpha);
	CHECK(model.listOfTextures[3].textureAlpha);

	const ase_peek::Shape shape(&body);
	REQUIRE(shape.vertices.size() == 4);
	REQUIRE(shape.triangles.size() == 2);
	CHECK(shape.triangles[1].Vertices[0] == 2);
	CHECK(shape.triangles[1].Vertices[2] == 3);
	CHECK(shape.triangles[0].localTextureHandle == 0);
	CHECK(shape.triangles[1].localTextureHandle == 1);
	CHECK(same(shape.triangles[0].faceNormal, glm::vec3(-0.0f, 1.0f, 0.0f)));
	CHECK(shape.triangles[0].uvdata.u1 == 1.0f);
	CHECK(shape.triangles[0].uvdata.v1 == 0.75f);
	CHECK(shape.triangles[0].uvdata.u2 == 0.0f);        // 250 is no texture coordinate
	CHECK(shape.vertices[0].aRGBLight == 0xffff7f00u);
	CHECK(shape.vertices[3].normal.y == doctest::Approx(0.8f));
	// positions are from the node's own place
	CHECK(same(shape.vertices[3].position, glm::vec3(2.0f, -2.5f, -3.0f)));
	CHECK(model.maxBox.y == 0.5f);
}

// (as 3D Studio MAX writes them: "%4d", so nothing but a space stands before 10000)
TEST_CASE("a model with over 10,000 vertices and faces")
{
	constexpr int kCount = 10001;
	std::string text = "*MATERIAL_COUNT 1\n*MATERIAL_CLASS \"Standard\"\n*BITMAP \"a.tga\"\n*GEOMOBJECT {\n"
		"*NODE_NAME \"big\"\n*TM_POS 0.0 0.0 0.0\n*MESH_NUMVERTEX 10001\n*MESH_NUMFACES 10001\n";
	for (int i = 0; i < kCount; i++)
		text += mc2::fmt::format("*MESH_VERTEX {:4d}\t{}\t0\t0\n", i, i);
	for (int i = 0; i < kCount; i++)
		text += mc2::fmt::format("*MESH_FACE {:4d}:A:{} B:1 C:2\n", i, i);
	for (int i = 0; i < kCount; i++)
		text += mc2::fmt::format("*MESH_FACENORMAL {}\t0\t0\t1\n", i);

	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	const ase_peek::Shape shape(model.listOfTypeShapes[0]);
	REQUIRE(shape.vertices.size() == kCount);
	REQUIRE(shape.triangles.size() == kCount);
	CHECK(shape.vertices[10000].position.x == -10000.0f);
	CHECK(shape.triangles[10000].Vertices[0] == 10000);
}

TEST_CASE("a model that is cut short is refused wherever the cut is")
{
	// up to the last number of the last normal there is always something missing
	const std::string text = seed("plain.ase");
	const size_t firstFaceNormal = text.find("*MESH_FACENORMAL 1");
	REQUIRE(firstFaceNormal != std::string::npos);
	const ase_peek::QuietAssets quiet;
	for (size_t length = 0; length < firstFaceNormal; length++)
		REQUIRE_FALSE(loads(text.substr(0, length)));
	// and one without its last vertex normals does without them
	CHECK(loads(text.substr(0, text.rfind("*MESH_VERTEXNORMAL"))));
}

TEST_CASE("a model without something it needs is refused")
{
	const std::string text = seed("two-materials.ase");
	REQUIRE(loads(text));
	for (const char* key : { "*MATERIAL_COUNT", "*MATERIAL_CLASS", "*NUMSUBMTLS", "*NODE_NAME", "*TM_POS", "*MESH_NUMVERTEX",
			"*MESH_NUMFACES", "*MESH_VERTEX ", "*MESH_FACE ", "A:", "C:", "*MESH_MTLID", "*MESH_TFACE ", "*MESH_TVERT ",
			"*MESH_CFACE ", "*MESH_VERTCOL ", "*MESH_FACENORMAL" })
	{
		INFO(key);
		CHECK_FALSE(loads(withoutAny(text, key)));
	}
	for (const char* name : { "bad-cut-position.ase", "bad-no-materials.ase", "bad-no-submaterial-count.ase",
			"bad-vertex-count.ase", "bad-face-count.ase", "bad-nameless-helper.ase", "bad-helpers-only.ase" })
	{
		INFO(name);
		CHECK_FALSE(loads(seed(name)));
	}
	CHECK_FALSE(loads(replaced(text, "*NUMSUBMTLS 2", "*NUMSUBMTLS -2")));
	CHECK_FALSE(loads(replaced(text, "*NUMSUBMTLS 2", "*NUMSUBMTLS 2000000000")));
}

TEST_CASE("a model without texture coordinates or colours")
{
	std::string text = replaced(seed("two-materials.ase"), "*MESH_NUMTVERTEX", "*GONE");
	text = replaced(text, "*MESH_NUMCVFACES", "*GONE");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	const ase_peek::Shape shape(model.listOfTypeShapes[1]);
	CHECK(shape.triangles[0].uvdata.v1 == 0.0f);
	CHECK(shape.vertices[0].aRGBLight == 0xff000000u);
}

// 3ae3b5a14e (Vulkan remaster): a list with a count of 0 was looked up for each face
TEST_CASE("a texture or colour face count of 0 is none")
{
	for (const char* key : { "*MESH_NUMTVFACES", "*MESH_NUMCVFACES" })
	{
		INFO(key);
		std::string text = seed("two-materials.ase");
		size_t count = 0;
		for (size_t at = 0; (at = text.find(key, at)) != std::string::npos; ++count)
		{
			at += std::strlen(key);
			const size_t digits = text.find_first_of("0123456789", at);
			text.replace(digits, text.find_first_not_of("0123456789", digits) - digits, "0");
		}
		REQUIRE(count > 0);
		for (const char* list : { "*MESH_TFACE ", "*MESH_CFACE " })
			if ((list[6] == 'T') == (key[9] == 'T'))
				text = withoutAny(text, list);
		CHECK(loads(text));
	}
}

TEST_CASE("a face of a vertex the shape has not got uses its first one")
{
	std::string text = seed("stray-vertex.ase");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	const ase_peek::Shape shape(model.listOfTypeShapes[0]);
	CHECK(shape.triangles[0].Vertices[1] == 1);
	CHECK(shape.triangles[0].Vertices[2] == 0);         // 99
	CHECK(shape.triangles[1].Vertices[0] == 0);         // -4
}

TEST_CASE("a material the model has not got is its first or last one")
{
	std::string text = seed("two-materials.ase");
	text = replaced(text, "*MESH_MTLID 0", "*MESH_MTLID -3");
	text = replaced(text, "*MESH_MTLID 1", "*MESH_MTLID 70");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	const ase_peek::Shape shape(model.listOfTypeShapes[1]);
	CHECK(shape.triangles[0].localTextureHandle == 0);
	CHECK(shape.triangles[1].localTextureHandle == 1);
}

TEST_CASE("a texture's name of any length")
{
	// too short to have an extension for its shadow's name to lose
	std::string shortName = replaced(seed("plain.ase"), "\\\\art\\hull.tga", "x");
	ase_peek::Model shortModel;
	REQUIRE(shortModel.ParseASEText(shortName, "test.ase"));
	CHECK(std::strcmp(shortModel.listOfTextures[0].textureName, "x") == 0);
	CHECK(std::strcmp(shortModel.listOfTextures[1].textureName, "X.tga") == 0);

	std::string text = replaced(seed("plain.ase"), "hull.tga", std::string(5000, 'n') + ".tga");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	const size_t size = sizeof(model.listOfTextures[0].textureName);
	CHECK(std::strlen(model.listOfTextures[0].textureName) == size - 1);
	const std::string shadow = model.listOfTextures[1].textureName;
	CHECK(shadow.size() < size);
	CHECK(shadow.substr(shadow.size() - 6) == "nX.tga");
}

TEST_CASE("an animation moves and turns its nodes")
{
	std::string text = seed("two-materials.ase");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	ase_peek::Movement movement;
	REQUIRE(movement.ParseASEText(text, "test.ase", &model));
	REQUIRE(movement.count == 2);
	CHECK(movement.GetNumFrames() == 4);
	CHECK(movement.GetFrameRate() == 30.0f);

	const TG_Animation& joint = movement.listOfAnimation[0];
	CHECK(std::strcmp(joint.nodeId, "joint_hip") == 0);
	REQUIRE(joint.pos);
	REQUIRE(joint.quat);
	CHECK(same(joint.pos[1], glm::vec3(-1.0f, 2.0f, 0.0f)));
	CHECK(same(joint.pos[2], joint.pos[1]));                // no sample for this frame
	CHECK(same(joint.pos[3], glm::vec3(-3.0f, 2.0f, 0.5f)));
	CHECK(joint.quat[0].w == 1.0f);
	CHECK(joint.quat[1].w == doctest::Approx(std::cos(0.25f)));

	const TG_Animation& body = movement.listOfAnimation[1];
	CHECK(body.pos == nullptr);
	REQUIRE(body.quat);
	CHECK(body.quat[3].w == doctest::Approx(std::cos(0.7854f)));
}

TEST_CASE("an animation that is broken is refused")
{
	const std::string text = seed("two-materials.ase");
	REQUIRE(moves(text));
	for (const char* key : { "*SCENE_FIRSTFRAME", "*SCENE_LASTFRAME", "*SCENE_FRAMESPEED", "*SCENE_TICKSPERFRAME" })
	{
		INFO(key);
		CHECK_FALSE(moves(replaced(text, key, "*GONE")));
	}
	CHECK_FALSE(moves(seed("huge-frames.ase")));
	CHECK_FALSE(moves(seed("backward-frames.ase")));
	CHECK_FALSE(moves(seed("cut-sample.ase")));
	CHECK_FALSE(moves(replaced(text, "*SCENE_TICKSPERFRAME 160", "*SCENE_TICKSPERFRAME 99999999999")));
	// one with no movement for these nodes is an animation that moves nothing
	CHECK(moves(text.substr(0, text.find("*TM_ANIMATION"))));
}

TEST_CASE("an animation cut anywhere stays inside its text")
{
	const std::string text = seed("two-materials.ase");
	ase_peek::Model model;
	REQUIRE(model.ParseASEText(text, "test.ase"));
	const ase_peek::QuietAssets quiet;
	for (size_t length = text.find("*TM_ANIMATION"); length < text.size(); length++)
	{
		const std::vector<char> exact(text.begin(), text.begin() + length);
		ase_peek::Movement movement;
		movement.ParseASEText({ exact.data(), exact.size() }, "test.ase", &model);
	}
}

TEST_CASE("an animation for a model that did not load")
{
	ase_peek::Model none;
	ase_peek::Movement movement;
	CHECK_FALSE(movement.ParseASEText(seed("two-materials.ase"), "test.ase", &none));
}

} // TEST_SUITE("AseReader")
