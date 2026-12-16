// The typed gate table (Gates/): the string parser per rule and kind, the live table and its
// reads, and, per row, that the gate reads every probe text the way the getenv expression it
// replaced did. The generic cases come from mc2-vulkan-remastered's tests/unit/test_gate.cpp.
#include "doctest.h"

#include "Gates/gate.h"
#include "Gates/gate_cold.h"
#include "Gates/gate_parse.h"
#include "Gates/gate_row.h"
#include "Gates/gate_table_dsl.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>

namespace gate = mc2::gate;
using gate::Kind;
using gate::Rule;
using gate::Tri;

namespace {

// Set (or clear, value == nullptr) a process environment variable and drop the gate's cached
// value; the old value is put back on destruction.
class EnvVar {
public:
    explicit EnvVar(const char* name) : name_(name) {
        const char* old = std::getenv(name);
        if (old != nullptr) { had_ = true; old_ = old; }
    }
    ~EnvVar() { apply(had_ ? old_.c_str() : nullptr); }
    EnvVar(const EnvVar&) = delete;
    EnvVar& operator=(const EnvVar&) = delete;
    void set(const char* value) const { apply(value); }

private:
    void apply(const char* value) const {
#ifdef _WIN32
        _putenv_s(name_.c_str(), value != nullptr ? value : "");  // "" removes the variable
#else
        if (value != nullptr) setenv(name_.c_str(), value, 1); else unsetenv(name_.c_str());
#endif
        gate::invalidate(name_);
    }
    std::string name_;
    bool had_ = false;
    std::string old_;
};

gate::Row boolRow(Rule rule, bool dflt) {
    return gate::rows::L(rule, "MC2_UNITTEST_BOOL", Kind::Bool, dflt, "test", "", "unit test row");
}

bool rowValue(const gate::Row& row, const char* text) {
    return (gate::detail::parseRow(row, text) & gate::detail::kRowBit) != 0;
}

float asFloat(std::uint64_t slot) {
    const std::uint32_t bits = static_cast<std::uint32_t>(slot);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

std::int32_t asInt(std::uint64_t slot) { return static_cast<std::int32_t>(static_cast<std::uint32_t>(slot)); }

bool isBad(const gate::Row& row, const char* text) {
    return (gate::detail::parseRow(row, text) & gate::detail::kBadBit) != 0;
}

// The probe texts every rule is tried on, in the order of the vector strings below.
constexpr const char* kProbeText[8] = {nullptr, "", "0", "false", "1", "yes", "10", "2.5"};

struct Vector {
    Rule rule;
    bool dflt;
    const char* bits;  // on(1)/off(0) per probe
};

constexpr Vector kVectors[] = {
    {Rule::Std, false, "00001111"},      {Rule::Std, true, "11001111"},
    {Rule::Lead0, false, "00011111"},    {Rule::Lead0Kill, true, "11011111"},
    {Rule::Lead0P, false, "01011111"},   {Rule::DefOnLead0, true, "10011111"},
    {Rule::Lead1, false, "00001010"},    {Rule::Exact1, false, "00001000"},
    {Rule::NonEmpty, false, "00111111"}, {Rule::Presence, false, "01111111"},
    {Rule::AtoiNZ, false, "00001011"},   {Rule::DefOnAtoiNZ, true, "10001011"},
    {Rule::Is01, false, "00101000"},     {Rule::Lead0Def, false, "00011111"},
    {Rule::Lead0Def, true, "11011111"},
};

// More texts for the per-row checks: the probes plus spellings the old readers told apart.
constexpr const char* kMoreText[] = {nullptr, "", "0", "00", "01", "false", "off", "no", "OFF", "1", "10", "11",
                                     "yes", "on", "true", "2", "2.5", "-1", "abc", " 1", "1 "};

const gate::Row& row(const char* name) {
    const auto info = gate::lookupName(name);
    REQUIRE(info.has_value());
    return gate::tableData()[info->index];
}

// The reader most Std rows replaced: GameOS/gameos/utils/str_bounded.cpp envFlagOr.
bool envFlagOr(const char* v, bool unsetDefault) {
    if (!v || !v[0]) return unsetDefault;
    for (const char* off : {"0", "false", "no", "off"}) {
        std::size_t i = 0;
        while (v[i] && off[i] && std::tolower(static_cast<unsigned char>(v[i])) == off[i]) ++i;
        if (!v[i] && !off[i]) return false;
    }
    return true;
}

template <typename Old>
void checkBoolRow(const char* name, Old old) {
    for (const char* t : kMoreText) {
        INFO(name << " text " << (t ? t : "(unset)"));
        CHECK(rowValue(row(name), t) == old(t));
    }
}

}  // namespace

TEST_SUITE("Gate") {

TEST_CASE("Bool rules reproduce the probe vectors of the idioms they replace") {
    for (const Vector& v : kVectors) {
        const gate::Row r = boolRow(v.rule, v.dflt);
        for (int i = 0; i < 8; ++i) {
            INFO("rule index " << static_cast<int>(v.rule) << " default " << v.dflt << " probe " << i);
            CHECK(rowValue(r, kProbeText[i]) == (v.bits[i] == '1'));
        }
    }
}

TEST_CASE("Std: the documented spellings, case-insensitively") {
    const gate::Row r = boolRow(Rule::Std, true);
    for (const char* off : {"0", "false", "FALSE", "Off", "no", "NO"}) CHECK_FALSE(rowValue(r, off));
    for (const char* on : {"1", "true", "TRUE", "On", "yes", "Yes"}) CHECK(rowValue(r, on));
    CHECK(rowValue(r, "") == true);       // empty gives the default
    CHECK(rowValue(r, nullptr) == true);  // unset gives the default
}

TEST_CASE("Std: an unknown non-empty string is on and flagged badvalue") {
    const gate::Row r = boolRow(Rule::Std, false);
    for (const char* text : {"banana", "2", "00", "-1", "0 ", " 1", "truee"}) {
        INFO(text);
        CHECK(rowValue(r, text));
        CHECK(isBad(r, text));
    }
    CHECK_FALSE(isBad(r, ""));
    CHECK_FALSE(isBad(r, nullptr));
}

TEST_CASE("Legacy rules never report badvalue") {
    for (const Vector& v : kVectors) {
        if (v.rule == Rule::Std) continue;
        for (const char* text : kProbeText) CHECK_FALSE(isBad(boolRow(v.rule, v.dflt), text));
        CHECK_FALSE(isBad(boolRow(v.rule, v.dflt), "banana"));
    }
}

TEST_CASE("Int rows: whole-string parse, empty and junk fall back to the default") {
    using namespace gate::rows;
    const gate::Row r = G("MC2_UNITTEST_INT", Int, 64, "test", "", "doc");
    auto val = [&](const char* t) { return asInt(gate::detail::parseRow(r, t)); };
    CHECK(val("128") == 128);
    CHECK(val("-5") == -5);
    CHECK(val(nullptr) == 64);
    CHECK(val("") == 64);
    for (const char* junk : {"abc", "12abc", " 5", "2.0", "5 "}) {
        INFO(junk);
        CHECK(val(junk) == 64);
        CHECK(isBad(r, junk));
    }
}

TEST_CASE("Int rows with range: Reject falls back, clamp clamps") {
    using namespace gate::rows;
    const gate::Row reject = G("MC2_UNITTEST_RNG", Int, 64, "test", "", "doc", range(16, 256));
    const gate::Row clamp = G("MC2_UNITTEST_CLAMP", Int, 64, "test", "", "doc", clampRange(16, 256));
    auto val = [](const gate::Row& r, const char* t) { return asInt(gate::detail::parseRow(r, t)); };
    CHECK(val(reject, "128") == 128);
    CHECK(val(reject, "300") == 64);
    CHECK(isBad(reject, "300"));
    CHECK(val(clamp, "300") == 256);
    CHECK(val(clamp, "3") == 16);
    CHECK_FALSE(isBad(clamp, "300"));
}

TEST_CASE("Prefix numerics are atoi/atof compatible") {
    using namespace gate::rows;
    const gate::Row i = P("MC2_UNITTEST_PI", Int, 7, "test", "", "doc");
    const gate::Row f = P("MC2_UNITTEST_PF", Float, 1.5, "test", "", "doc");
    auto ival = [&](const char* t) { return asInt(gate::detail::parseRow(i, t)); };
    auto fval = [&](const char* t) { return asFloat(gate::detail::parseRow(f, t)); };
    CHECK(ival("12abc") == 12);
    CHECK(ival("2.0") == 2);
    CHECK(ival(nullptr) == 7);
    CHECK(ival("") == 7);
    CHECK(ival("abc") == 0);  // atoi() says 0; flagged
    CHECK(isBad(i, "abc"));
    CHECK(fval("2.5x") == 2.5f);
    CHECK(fval("abc") == 0.0f);
    CHECK(fval(nullptr) == 1.5f);
}

TEST_CASE("Float rows: whole-string parse, non-finite rejected") {
    using namespace gate::rows;
    const gate::Row r = G("MC2_UNITTEST_FLT", Float, 0.5, "test", "", "doc");
    auto val = [&](const char* t) { return asFloat(gate::detail::parseRow(r, t)); };
    CHECK(val("2.25") == 2.25f);
    CHECK(val("1e2") == 100.0f);
    CHECK(val(nullptr) == 0.5f);
    for (const char* bad : {"abc", "2.5x", "nan", "inf"}) {
        INFO(bad);
        CHECK(val(bad) == 0.5f);
        CHECK(isBad(r, bad));
    }
}

TEST_CASE("Float text: the strtof fallback keeps from_chars' grammar") {
    // libc++ before LLVM 20 (macOS, the Quest) has no float from_chars and takes the strtof path.
    struct Case { const char* text; bool ok; float value; };
    const Case cases[] = {{"2.25", true, 2.25f}, {"-1.5", true, -1.5f}, {".5", true, 0.5f}, {"5.", true, 5.0f},
                          {"1e2", true, 100.0f}, {"0", true, 0.0f}, {"-0", true, -0.0f},
                          {"", false, 0}, {"+1", false, 0}, {" 1", false, 0}, {"1 ", false, 0}, {"--1", false, 0},
                          {"0x10", false, 0}, {"-0x1p3", false, 0}, {"1e", false, 0}, {"abc", false, 0},
                          {"1e99", false, 0}, {"-", false, 0}, {".", false, 0}};
    for (const Case& c : cases) {
        INFO((c.text));
        for (const bool useStrtof : {false, true}) {
            float x = 7.0f;
            const bool ok = gate::detail::parseFloatText(c.text, c.text + std::strlen(c.text), x, useStrtof);
            CHECK(ok == c.ok);
            if (ok && c.ok) CHECK(x == c.value);
        }
    }
    // inf and nan parse on both paths; parseRow then refuses them as non-finite
    for (const char* t : {"inf", "-inf", "nan", "INF"}) {
        INFO((t));
        float a = 0.0f, b = 0.0f;
        CHECK(gate::detail::parseFloatText(t, t + std::strlen(t), a, false) ==
              gate::detail::parseFloatText(t, t + std::strlen(t), b, true));
    }
}

TEST_CASE("Enum rows: case-insensitive token, unknown falls back with badvalue") {
    using namespace gate::rows;
    const gate::Row r = G("MC2_UNITTEST_ENUM", Enum, "a", "test", "", "doc", tokens("a|b|c"));
    auto val = [&](const char* t) { return asInt(gate::detail::parseRow(r, t)); };
    CHECK(val("b") == 1);
    CHECK(val("C") == 2);
    CHECK(val(nullptr) == 0);
    CHECK(val("zzz") == 0);
    CHECK(isBad(r, "zzz"));
}

TEST_CASE("parseBool is the Std rule and reports badvalue") {
    bool bad = true;
    CHECK(gate::parseBool(nullptr, true, &bad) == true);
    CHECK_FALSE(bad);
    CHECK(gate::parseBool("No", true, &bad) == false);
    CHECK(gate::parseBool("ON", false, &bad) == true);
    CHECK_FALSE(bad);
    CHECK(gate::parseBool("banana", false, &bad) == true);
    CHECK(bad);
}

TEST_CASE("reader types follow the row's kind; Tri and Token do not convert to bool") {
    static_assert(!std::is_convertible_v<Tri, bool>);
    static_assert(std::is_same_v<decltype(gate::get<"MC2_STOP_EXITS">()), bool>);
    static_assert(std::is_same_v<decltype(gate::get<"MC2_XR_MSAA">()), std::int32_t>);
    static_assert(std::is_same_v<decltype(gate::get<"MC2_VR_SCALE">()), float>);
    static_assert(std::is_same_v<decltype(gate::get<"MC2_CONFIG_DUMP">()), gate::Token>);
    static_assert(!std::is_convertible_v<gate::Token, bool>);
    EnvVar dump("MC2_CONFIG_DUMP");
    dump.set("ALL");
    CHECK(gate::is<"MC2_CONFIG_DUMP", "all">());
    dump.set(nullptr);
    CHECK(gate::is<"MC2_CONFIG_DUMP", "default">());
}

TEST_CASE("table is sorted, unique and every name round-trips through lookupName") {
    const gate::Row* rows = gate::tableData();
    const std::size_t n = gate::tableSize();
    REQUIRE(n == gate::detail::kGateCount);
    for (std::size_t i = 0; i < n; ++i) {
        if (i > 0) CHECK((rows[i - 1].name < rows[i].name));
        const auto info = gate::lookupName(rows[i].name);
        REQUIRE(info.has_value());
        CHECK(info->index == i);
        CHECK(info->kind == gate::detail::kIndex[i].kind);
        CHECK(info->rule == gate::detail::kIndex[i].rule);
        CHECK(rows[i].verified);     // every row of ours has a typed reader
        CHECK_FALSE(rows[i].doc.empty());
    }
    CHECK_FALSE(gate::lookupName("MC2_NOT_A_GATE").has_value());
    CHECK_FALSE(gate::lookupName("mc2_stop_exits").has_value());
}

TEST_CASE("a read caches until invalidate; raw and str read fresh") {
    EnvVar env("MC2_XR_MSAA");
    env.set("2");
    CHECK(gate::get<"MC2_XR_MSAA">() == 2);
#ifdef _WIN32
    _putenv_s("MC2_XR_MSAA", "8");
#else
    setenv("MC2_XR_MSAA", "8", 1);
#endif
    CHECK(gate::get<"MC2_XR_MSAA">() == 2);   // cached
    gate::invalidate("MC2_XR_MSAA");
    CHECK(gate::get<"MC2_XR_MSAA">() == 8);
    env.set(nullptr);
    CHECK(gate::get<"MC2_XR_MSAA">() == 4);   // the default
    CHECK_FALSE(gate::isSet<"MC2_XR_MSAA">());

    EnvVar pose("MC2_XR_POSE");
    pose.set(nullptr);
    CHECK(gate::raw<"MC2_XR_POSE">() == nullptr);
    pose.set("0,0,0,1");
    REQUIRE(gate::raw<"MC2_XR_POSE">() != nullptr);
    CHECK(std::string(gate::raw<"MC2_XR_POSE">()) == "0,0,0,1");
    CHECK(gate::str<"MC2_XR_POSE">() == "0,0,0,1");
}

TEST_CASE("ScopedOverride sets the variable for its scope and puts the old value back") {
    EnvVar env("MC2_STOP_EXITS");
    env.set("0");
    CHECK_FALSE(gate::get<"MC2_STOP_EXITS">());
    {
        gate::ScopedOverride<"MC2_STOP_EXITS"> on("1");
        CHECK(gate::get<"MC2_STOP_EXITS">());
        REQUIRE(std::getenv("MC2_STOP_EXITS") != nullptr);
        CHECK(std::string(std::getenv("MC2_STOP_EXITS")) == "1");
    }
    CHECK_FALSE(gate::get<"MC2_STOP_EXITS">());
    {
        gate::ScopedOverride<"MC2_STOP_EXITS"> cleared(nullptr);
        CHECK(std::getenv("MC2_STOP_EXITS") == nullptr);
        CHECK(gate::get<"MC2_STOP_EXITS">());   // unset: the default, on
    }
    REQUIRE(std::getenv("MC2_STOP_EXITS") != nullptr);
    CHECK(std::string(std::getenv("MC2_STOP_EXITS")) == "0");
}

TEST_CASE("dumpConfig lists the rows the environment sets, warns on bad and unregistered values") {
    EnvVar set("MC2_XR_MSAA");
    EnvVar bad("MC2_STOP_EXITS");
    EnvVar unknown("MC2_UNITTEST_NOT_A_ROW");
    set.set("2");
    bad.set("banana");
    unknown.set("1");
    std::FILE* f = std::tmpfile();
    REQUIRE(f != nullptr);
    gate::DumpOptions opts;
    opts.exitOnStrict = false;
    const gate::DumpSummary sum = gate::dumpConfigWith(f, opts);
    std::rewind(f);
    std::string text;
    char buf[512];
    while (std::fgets(buf, sizeof buf, f)) text += buf;
    std::fclose(f);
    CHECK(sum.total == gate::tableSize());
    CHECK(sum.set >= 2);
    CHECK(sum.unregistered >= 1);
    CHECK(sum.badvalue >= 1);
    CHECK(text.find("[CONFIG v1] name=MC2_XR_MSAA kind=int value=2 src=env") != std::string::npos);
    CHECK(text.find("warn=badvalue name=MC2_STOP_EXITS") != std::string::npos);
    CHECK(text.find("warn=unregistered name=MC2_UNITTEST_NOT_A_ROW") != std::string::npos);
    CHECK(text.find("[CONFIG v1] summary total=") != std::string::npos);
}

// ---------------------------------------------------------------------------
// Our rows: each reads every text as the getenv expression it replaced did
// ---------------------------------------------------------------------------

TEST_CASE("Bool rows reproduce the readers they replaced") {
    auto lead1 = [](const char* v) { return v && v[0] == '1'; };
    auto notLead0 = [](const char* v) { return !(v && v[0] == '0'); };
    for (const char* n : {"MC2_AR_TABLE", "MC2_DRAW_ALL", "MC2_OFFMAP_REPORT", "MC2_OVERLAY_TEST", "MC2_SCREEN_KEYBOARD", "MC2_VR_GAME_PITCH",
                          "MC2_VR_PATHS", "MC2_XR_HUD_EVERY_FRAME", "MC2_XR_PICK_LOG", "MC2_XR_STICK_LOG", "MC2_XR_TABLE"})
        checkBoolRow(n, lead1);
    for (const char* n : {"MC2_LOG_FILE", "MC2_MESH_LIST", "MC2_XR", "MC2_XR_EYES", "MC2_XR_FOLLOW", "MC2_XR_HUD_MIPS"})
        checkBoolRow(n, notLead0);
    checkBoolRow("MC2_SHADER_HOT_RELOAD", [](const char* v) { return v && v[0] == '1' && v[1] == '\0'; });
    checkBoolRow("MC2_STOP_EXITS", [](const char* v) { return envFlagOr(v, true); });
    checkBoolRow("MC2_TOUCH", [](const char* v) { return envFlagOr(v, true); });
    checkBoolRow("MC2_FREE_CAMERA", [](const char* v) { return envFlagOr(v, false); });
    checkBoolRow("MC2_SHOT_DEPTH", [](const char* v) { return envFlagOr(v, false); });
    checkBoolRow("MC2_DUMP_OBJECTS", [](const char* v) { return v != nullptr; });
    checkBoolRow("MC2_UISMOKE_SAVES", [](const char* v) { return v != nullptr; });
}

TEST_CASE("MC2_PATH_WORKER: when set, its leading '1'; unset leaves the choice to the game") {
    for (const char* t : kMoreText) {
        INFO((t ? t : "(unset)"));
        const std::uint64_t s = gate::detail::parseRow(row("MC2_PATH_WORKER"), t);
        const bool set = (gate::detail::flagsOf(s) & gate::detail::fSet) != 0;
        CHECK(set == (t != nullptr));
        if (set) CHECK(((s & gate::detail::kRowBit) != 0) == (t[0] == '1'));
    }
}

TEST_CASE("MC2_VSYNC: only exactly 0 turns vsync off") {
    EnvVar env("MC2_VSYNC");
    for (const char* t : kMoreText) {
        INFO((t ? t : "(unset)"));
        env.set(t);
#ifdef _WIN32
        if (t != nullptr && t[0] == '\0') continue;   // the Windows CRT cannot hold an empty value
#endif
        const bool old = !(t && t[0] == '0' && t[1] == '\0');
        CHECK((gate::state<"MC2_VSYNC">() != Tri::Off) == old);
    }
}

TEST_CASE("numeric rows: atoi/atof of the text when set, the old default when unset") {
    struct IntCase { const char* name; std::int32_t unset; };
    for (const IntCase c : {IntCase{"MC2_XR_MSAA", 4}, IntCase{"MC2_XR_LOGIC_HZ", 30}, IntCase{"MC2_GATE_TRACE", 0},
                            IntCase{"MC2_NET_RESULTS_FRAMES", 1}, IntCase{"MC2_FUZZ_REPLAY_MUTANTS", 150},
                            IntCase{"MC2_NET_LAG_MS", 0}, IntCase{"MC2_UISMOKE_HOLD", 0}, IntCase{"MC2_XR_SHOT", 0}}) {
        const gate::Row& r = row(c.name);
        CHECK(asInt(gate::detail::parseRow(r, nullptr)) == c.unset);
        for (const char* t : {"0", "2", "10", "-1", "2.5", "abc", "12abc"}) {
            INFO(c.name << " text " << t);
            CHECK(asInt(gate::detail::parseRow(r, t)) == std::atoi(t));
        }
    }
    struct FloatCase { const char* name; float unset; };
    for (const FloatCase c : {FloatCase{"MC2_VR_SCALE", 1.0f}, FloatCase{"MC2_NET_LOSS_PERCENT", 0.0f},
                              FloatCase{"MC2_OFFMAP_AFTER", 0.0f}, FloatCase{"MC2_UISMOKE_TIMEOUT", 0.0f}}) {
        const gate::Row& r = row(c.name);
        CHECK(asFloat(gate::detail::parseRow(r, nullptr)) == c.unset);
        for (const char* t : {"0", "2", "2.5", "-1", "abc", "1.5x"}) {
            INFO(c.name << " text " << t);
            CHECK(asFloat(gate::detail::parseRow(r, t)) == static_cast<float>(std::atof(t)));
        }
    }
}

}  // TEST_SUITE
