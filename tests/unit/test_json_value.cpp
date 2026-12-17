// tests/unit/test_json_value.cpp: the JSON reader for models.json and .glb
// files (mclib/json_value.h).

#include "doctest.h"

#include "json_value.h"

#include <optional>
#include <string>

namespace
{

std::optional<json::Value> read(const std::string& text)
{
	std::string error;
	return json::parse(text, error);
}

bool rejects(const std::string& text)
{
	std::string error;
	const bool rejected = !json::parse(text, error).has_value();
	if (rejected)
		CHECK_FALSE(error.empty());
	return rejected;
}

}

TEST_SUITE("JsonValue")
{
	TEST_CASE("an object, an array and each kind of value")
	{
		const auto v = read(R"({"name": "tower", "n": 3, "on": true, "off": false, "none": null, "list": [1, "a", []]})");
		REQUIRE(v);
		REQUIRE(v->isObject());
		CHECK(v->size() == 6);
		CHECK((*v)["name"].string() == "tower");
		CHECK((*v)["n"].number() == 3.0);
		CHECK((*v)["on"].isBool());
		CHECK((*v)["on"].boolean());
		CHECK_FALSE((*v)["off"].boolean());
		CHECK((*v)["none"].isNull());
		CHECK((*v)["list"].isArray());
		CHECK((*v)["list"].size() == 3);
		CHECK((*v)["list"][size_t(1)].string() == "a");
		CHECK((*v)["list"][size_t(2)].isArray());
		CHECK(v->has("none"));
		CHECK_FALSE(v->has("missing"));
	}

	TEST_CASE("a missing key or index is a null value, never a fault")
	{
		const auto v = read(R"({"a": [1]})");
		REQUIRE(v);
		CHECK((*v)["b"].isNull());
		CHECK((*v)["b"]["c"][size_t(4)].isNull());
		CHECK((*v)["a"][size_t(1)].isNull());
		CHECK((*v)["a"]["key"].isNull());
		CHECK((*v)[size_t(0)].isNull());
	}

	TEST_CASE("a key given twice: the last value counts")
	{
		const auto v = read(R"({"k": 1, "k": 2})");
		REQUIRE(v);
		CHECK((*v)["k"].number() == 2.0);
	}

	TEST_CASE("numbers")
	{
		const auto v = read("[0, -2.5, 1e3, 0.1, 1.5E-5, 123456789012345678901234, -0, 3.4028234663852886e38]");
		REQUIRE(v);
		CHECK((*v)[size_t(0)].number() == 0.0);
		CHECK((*v)[size_t(1)].number() == -2.5);
		CHECK((*v)[size_t(2)].number() == 1000.0);
		CHECK((*v)[size_t(3)].number() == doctest::Approx(0.1).epsilon(1e-15));
		CHECK((*v)[size_t(4)].number() == doctest::Approx(1.5e-5).epsilon(1e-15));
		CHECK((*v)[size_t(5)].number() == doctest::Approx(1.2345678901234568e23).epsilon(1e-15));
		CHECK((*v)[size_t(6)].number() == 0.0);
		CHECK(float((*v)[size_t(7)].number()) == 3.4028234663852886e38f);
	}

	TEST_CASE("index: a whole number in range, or nothing")
	{
		const auto v = read("[3, 3.5, -1, 1e10, \"3\", 4294967295]");
		REQUIRE(v);
		CHECK((*v)[size_t(0)].index() == std::optional<uint32_t>(3));
		CHECK_FALSE((*v)[size_t(1)].index());
		CHECK_FALSE((*v)[size_t(2)].index());
		CHECK_FALSE((*v)[size_t(3)].index());
		CHECK_FALSE((*v)[size_t(4)].index());
		CHECK((*v)[size_t(5)].index() == std::optional<uint32_t>(4294967295u));
		CHECK_FALSE((*v)[size_t(0)].index(2));
	}

	TEST_CASE("strings: escapes and UTF-8")
	{
		const auto v = read(R"(["a\"b\\c\/d\n\t", "\u00e9", "\ud83d\ude00", "caf\u00E9"])");
		REQUIRE(v);
		CHECK((*v)[size_t(0)].string() == "a\"b\\c/d\n\t");
		CHECK((*v)[size_t(1)].string() == "\xC3\xA9");
		CHECK((*v)[size_t(2)].string() == "\xF0\x9F\x98\x80");
		CHECK((*v)[size_t(3)].string() == "caf\xC3\xA9");
	}

	TEST_CASE("a byte order mark and white space around the value")
	{
		const auto v = read("\xEF\xBB\xBF \r\n\t{} \n");
		REQUIRE(v);
		CHECK(v->isObject());
	}

	TEST_CASE("text that is not JSON is turned down with a reason")
	{
		CHECK(rejects(""));
		CHECK(rejects("{"));
		CHECK(rejects("[1,]"));
		CHECK(rejects("{\"a\":1,}"));
		CHECK(rejects("{a:1}"));
		CHECK(rejects("[01]"));
		CHECK(rejects("[1.]"));
		CHECK(rejects("[.5]"));
		CHECK(rejects("[-]"));
		CHECK(rejects("[1e]"));
		CHECK(rejects("[1e999]"));
		CHECK(rejects("[tru]"));
		CHECK(rejects("[\"a\x01\"]"));
		CHECK(rejects("[\"\\x\"]"));
		CHECK(rejects("[\"\\u12G4\"]"));
		CHECK(rejects("[\"open"));
		CHECK(rejects("{} {}"));
		CHECK(rejects("[NaN]"));
	}

	TEST_CASE("nesting is limited")
	{
		CHECK(read(std::string(64, '[') + std::string(64, ']')));
		CHECK(rejects(std::string(65, '[') + std::string(65, ']')));
		CHECK(rejects(std::string(100000, '[')));
	}

	TEST_CASE("the number of values is limited")
	{
		std::string error;
		CHECK(json::parse("[1, 2, 3]", error, 4));
		CHECK_FALSE(json::parse("[1, 2, 3, 4]", error, 4));
		CHECK(error.find("too many") != std::string::npos);
	}
}
