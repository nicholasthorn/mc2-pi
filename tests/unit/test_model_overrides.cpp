// tests/unit/test_model_overrides.cpp: models.json, the remaster's list of
// render-only model overrides (mclib/model_overrides.h).

#include "doctest.h"

#include "model_overrides.h"

#include <string>
#include <vector>

namespace
{

const char* kDir = "mods/props/data/model_overrides";

struct Result
{
	std::vector<model_overrides::Record> records;
	std::vector<std::string> notes;
};

Result parse(const std::string& text)
{
	Result r;
	model_overrides::parse(text, kDir, r.records, r.notes);
	return r;
}

// one record with the fields the remaster requires, then extra
std::string record(const std::string& replaces, const std::string& source, const std::string& extra = "")
{
	return "{\"type\":\"model\",\"replaces\":\"" + replaces + "\",\"source\":\"" + source
		+ "\",\"renderOnly\":true,\"scale\":1.0,\"fallback\":\"stock\"" + extra + "}";
}

std::string list(const std::string& records)
{
	return "{\"overrides\":[" + records + "]}";
}

std::string dropped(const std::string& text)
{
	const Result r = parse(text);
	CHECK(r.records.empty());
	REQUIRE(r.notes.size() == 1);
	return r.notes[0];
}

}

TEST_SUITE("ModelOverrides")
{
	TEST_CASE("a record as the remaster's how-to writes it")
	{
		const Result r = parse(list(record("staticProp:LookoutTower", "howto_tower/howto_tower.glb")));
		CHECK(r.notes.empty());
		REQUIRE(r.records.size() == 1);
		const model_overrides::Record& rec = r.records[0];
		CHECK(rec.cls == "staticprop");
		CHECK(rec.name == "lookouttower");
		CHECK(rec.source == "mods/props/data/model_overrides/howto_tower/howto_tower.glb");
		CHECK(rec.destroyed.empty());
		CHECK_FALSE(rec.upAxisY);
	}

	TEST_CASE("a destroyed model, an up axis, a tree and a matching class")
	{
		const Result r = parse(list(record("tree:Pine1", "trees\\\\pine.GLB",
			",\"class\":\"Tree\",\"upAxis\":\"Y\",\"destroyed\":{\"source\":\"trees/pine_dead.glb\"},\"lods\":[{\"lod\":1}]")));
		CHECK(r.notes.empty());
		REQUIRE(r.records.size() == 1);
		CHECK(r.records[0].cls == "tree");
		CHECK(r.records[0].source == "mods/props/data/model_overrides/trees/pine.GLB");
		CHECK(r.records[0].destroyed == "mods/props/data/model_overrides/trees/pine_dead.glb");
		CHECK(r.records[0].upAxisY);
	}

	TEST_CASE("scale may be left out")
	{
		const Result r = parse(list("{\"type\":\"model\",\"replaces\":\"staticProp:a\",\"source\":\"a.glb\","
			"\"renderOnly\":true,\"fallback\":\"stock\"}"));
		CHECK(r.records.size() == 1);
	}

	TEST_CASE("records the remaster would drop are dropped, with the reason")
	{
		const std::string good = record("staticProp:a", "a.glb");
		auto change = [&](const std::string& from, const std::string& to) {
			std::string text = good;
			const size_t at = text.find(from);
			REQUIRE(at != std::string::npos);
			text.replace(at, from.size(), to);
			return dropped(list(text));
		};
		CHECK(change("\"model\"", "\"mesh\"").find("\"type\"") != std::string::npos);
		CHECK(change("true", "false").find("renderOnly") != std::string::npos);
		CHECK(change("true", "\"yes\"").find("renderOnly") != std::string::npos);
		CHECK(change("\"stock\"", "\"none\"").find("fallback") != std::string::npos);
		CHECK(change("1.0", "2.0").find("scale") != std::string::npos);
		CHECK(change("staticProp:a", "building:a").find("replaces") != std::string::npos);
		CHECK(change("staticProp:a", "staticProp:").find("replaces") != std::string::npos);
		CHECK(change("staticProp:a", "a").find("replaces") != std::string::npos);
		CHECK(change("staticProp:a", "vehicle:a").find("vehicle") != std::string::npos);
		CHECK(change("\"fallback\"", "\"class\":\"tree\",\"fallback\"").find("class") != std::string::npos);
		CHECK(parse(list(record("staticProp:a", "a.glb", ",\"class\":\"staticProp\""))).records.size() == 1);
	}

	TEST_CASE("a model must be a .glb inside the folder")
	{
		for (const char* source : { "../other/a.glb", "/abs/a.glb", "c:/a.glb", "a//b.glb", "./a.glb", "a/../../b.glb",
				"a.gltf", "a.glb.txt", ".glb", "", "  " })
		{
			CAPTURE(source);
			CHECK(dropped(list(record("staticProp:a", source))).find("source") != std::string::npos);
		}
	}

	TEST_CASE("a bad destroyed model leaves the record, without it")
	{
		const Result r = parse(list(record("staticProp:a", "a.glb", ",\"destroyed\":{\"source\":\"../b.glb\"}")));
		REQUIRE(r.records.size() == 1);
		CHECK(r.records[0].destroyed.empty());
		CHECK(r.notes.size() == 1);
	}

	TEST_CASE("files that are not a list of overrides")
	{
		CHECK(dropped("{").find("not read") == 0);
		CHECK(dropped("[]").find("not read") == 0);
		CHECK(dropped("{\"overrides\":{}}").find("not read") == 0);
		CHECK(parse("{\"overrides\":[]}").notes.empty());
		// an entry that is not an object is a record without the fields
		CHECK(dropped(list("3")).find("\"type\"") != std::string::npos);
	}

	TEST_CASE("find: any case, the last record added wins")
	{
		std::vector<model_overrides::Record> records;
		std::vector<std::string> notes;
		model_overrides::parse(list(record("staticProp:Tower", "low.glb") + "," + record("tree:Tower", "tree.glb")),
			"mods/low/data/model_overrides", records, notes);
		model_overrides::parse(list(record("staticProp:tower", "high.glb")), "mods/high/data/model_overrides", records, notes);
		CHECK(notes.empty());
		const std::optional<model_overrides::Record> r = model_overrides::find(records, "STATICPROP", "TOWER");
		REQUIRE(r);
		CHECK(r->source == "mods/high/data/model_overrides/high.glb");
		REQUIRE(model_overrides::find(records, "tree", "tower"));
		CHECK(model_overrides::find(records, "tree", "tower")->source == "mods/low/data/model_overrides/tree.glb");
		CHECK_FALSE(model_overrides::find(records, "staticprop", "other"));
	}
}
