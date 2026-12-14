// Tests for GameOS/gameos/utils/mc2log.*: MC2_LOG parsing, the exact bytes of events and lines,
// decoration, runtime templates, and the rate limiter. Output is captured through the stream
// override into a scratch file in the working directory.
#include "doctest.h"

#include "GameOS/gameos/utils/mc2log.h"

#include <cstdio>
#include <string>

namespace {

namespace lg = mc2::log;

// Routes one stream into a scratch file for the life of the object and reads it back.
struct Capture {
    lg::Stream stream;
    const char* name;
    std::FILE* f;
    Capture(lg::Stream s, const char* file) : stream(s), name(file), f(std::fopen(file, "w+b")) {
        REQUIRE(f);
        lg::resetForTest();
        lg::setStreamOverrideForTest(stream, f);
    }
    ~Capture() {
        lg::setStreamOverrideForTest(stream, nullptr);
        lg::resetForTest();
        std::fclose(f);
        std::remove(name);
    }
    std::string text() {
        std::fflush(f);
        std::rewind(f);
        std::string out;
        char buf[512];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
        std::rewind(f);
        return out;
    }
};

}  // namespace

TEST_SUITE("mc2log") {

TEST_CASE("events are the old printf lines, byte for byte") {
    Capture out(lg::Stream::Out, "test_mc2log_out.tmp");
    const char* mission = "mc2_01";
    long frame = 3000;
    unsigned hash = 0xbeefu;
    MC2_EVENT_NOVER_OUT(Smoke, "MISSION", "{} started", mission);
    MC2_EVENT_NOVER_OUT(Smoke, "AUTOEXIT", "{} gameplay frames in {:.1f} s ({:.1f} fps)", frame, 100.04, 29.96);
    MC2_EVENT_NOVER_OUT(Smoke, "STATEHASH", "{:08x}", hash);
    MC2_EVENT_NOVER_OUT(Perf, "BENCH", "frame {}: camera at {:.0f}, {:.0f}, look {:.2f}", frame, 12.5, -3.5, 0.125);
    MC2_EVENT_OUT(Perf, "CONFIG", 1, "{}={}", "NAME", 1);

    char expect[512];
    std::snprintf(expect, sizeof(expect),
                  "[MISSION] %s started\n"
                  "[AUTOEXIT] %ld gameplay frames in %.1f s (%.1f fps)\n"
                  "[STATEHASH] %08x\n"
                  "[BENCH] frame %ld: camera at %.0f, %.0f, look %.2f\n"
                  "[CONFIG v1] NAME=1\n",
                  mission, frame, 100.04, 29.96, hash, frame, 12.5, -3.5, 0.125);
    CHECK(out.text() == expect);
}

TEST_CASE("events obey only the category switch") {
    Capture err(lg::Stream::Err, "test_mc2log_err.tmp");
    lg::setSpec("perf:error");                        // a level does not silence events
    MC2_EVENT_NOVER(Perf, "BENCH", "kept");
    lg::setSpec("perf:off");                          // "off" does
    MC2_EVENT_NOVER(Perf, "BENCH", "dropped");
    MC2_EVENT_NOVER(Smoke, "MISSION", "other category");
    CHECK(err.text() == "[BENCH] kept\n[MISSION] other category\n");
}

TEST_CASE("free-form lines: levels, decoration, and arguments not evaluated when off") {
    Capture err(lg::Stream::Err, "test_mc2log_err2.tmp");
    int evaluated = 0;
    auto touch = [&] { return ++evaluated; };
    MC2_LOG(Render, Info, "info {}", touch());
    MC2_LOG(Render, Debug, "debug {}", touch());     // below the default threshold
    CHECK(evaluated == 1);
    lg::setSpec("render:debug");
    MC2_LOG(Render, Debug, "debug {}", touch());
    CHECK(evaluated == 2);
    lg::detail::g_decorate.store(true);
    MC2_LOG(Net, Warn, "lag {} ms", 250);
    CHECK(err.text() == "info 1\ndebug 2\n[warn net] lag 250 ms\n");
}

TEST_CASE("unset or plain MC2_LOG changes nothing") {
    CHECK_FALSE(lg::parseSpec("").isSpec);
    CHECK_FALSE(lg::parseSpec("1").isSpec);
    CHECK(lg::parseSpec("1").errors == 0);
    lg::resetForTest();
    lg::setSpec("1");
    for (size_t i = 0; i < lg::kCatCount; ++i) {
        CHECK(lg::enabled(lg::Cat(i), lg::Level::Info));
        CHECK_FALSE(lg::enabled(lg::Cat(i), lg::Level::Debug));
        CHECK(lg::eventEnabled(lg::Cat(i)));
    }
}

TEST_CASE("MC2_LOG spec grammar") {
    const auto p = lg::parseSpec(" Render:DEBUG , net=warn,*:error,ai=path+goals, bogus:info, mech:loud, :x");
    CHECK(p.isSpec);
    CHECK(p.errors == 3);
    // '*' comes later than render and net, so it wins for both: tokens apply in order.
    CHECK(p.levelSet[size_t(lg::Cat::Render)]);
    CHECK(p.level[size_t(lg::Cat::Render)] == lg::Level::Error);
    CHECK(p.level[size_t(lg::Cat::Net)] == lg::Level::Error);
    REQUIRE(p.topics.size() == 2);
    CHECK(p.topics[0].cat == lg::Cat::Ai);
    CHECK(p.topics[0].name == "path");
    CHECK(p.topics[1].name == "goals");

    const auto q = lg::parseSpec("terrain:off,gl:trace");
    CHECK(q.eventOff[size_t(lg::Cat::Terrain)]);
    CHECK_FALSE(q.eventOff[size_t(lg::Cat::Gl)]);
    CHECK(q.level[size_t(lg::Cat::Gl)] == lg::Level::Trace);

    lg::resetForTest();
    lg::setSpec("ai=path");
    CHECK(lg::topicEnabled(lg::Cat::Ai, "path"));
    CHECK_FALSE(lg::topicEnabled(lg::Cat::Ai, "goals"));
    CHECK_FALSE(lg::topicEnabled(lg::Cat::Mech, "path"));
    lg::resetForTest();
    CHECK_FALSE(lg::topicEnabled(lg::Cat::Ai, "path"));
}

TEST_CASE("runtime templates report a mismatch instead of failing") {
    Capture err(lg::Stream::Err, "test_mc2log_err3.tmp");
    std::string tmpl = "{} and {}";
    MC2_LOGV(Ui, Info, tmpl, 1, 2);
    MC2_LOGV(Ui, Info, tmpl, 1);
    CHECK(err.text() ==
          "1 and 2\n{} and {}\n[LOG FORMAT ERROR] the format string does not match its arguments\n");
}

TEST_CASE("rate limit and once") {
    const uint64_t key = 0x1234;
    CHECK(lg::allowRateAt(key, 2.0, 1000));
    CHECK_FALSE(lg::allowRateAt(key, 2.0, 1000 + 400000000));    // 0.4 s later: under 2 per second
    CHECK(lg::allowRateAt(key, 2.0, 1000 + 500000000));          // 0.5 s later
    CHECK_FALSE(lg::allowRateAt(key + 1, 0.0, 1));               // a zero rate never logs
    CHECK(lg::allowRateAt(key + 2, 1e-15, 1));                   // a tiny rate: once, no overflow (UBSan)
    CHECK_FALSE(lg::allowRateAt(key + 2, 1e-15, 2));
    CHECK(lg::allowOnce(0x5678));
    CHECK_FALSE(lg::allowOnce(0x5678));
}

TEST_CASE("names") {
    CHECK(std::string(lg::catName(lg::Cat::Smoke)) == "smoke");
    CHECK(std::string(lg::levelName(lg::Level::Warn)) == "warn");
    CHECK(std::string(lg::catName(lg::Cat::Count)) == "?");
}

}  // TEST_SUITE
