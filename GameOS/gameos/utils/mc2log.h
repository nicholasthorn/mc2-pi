// mc2log.h -- the logging facade, namespace mc2::log: the API of mc2-vulkan-remastered's
// GameOS/gameos/utils/mc2log.h, on mclib/mc2format.h instead of <format> (Raspberry Pi OS Bookworm's
// GCC 12 has none; see mc2format.h). Call sites are written exactly as there.
//
//  * The level and category check happens INSIDE the macro, before the format string or any argument
//    expression is evaluated.
//  * Literal format strings are checked at compile time (mc2::fmt::format_string); a runtime or
//    data-supplied template goes through MC2_LOGV, which reports a bad one instead of failing.
//  * Thresholds and event switches are constinit with their defaults, so logging before init() and
//    before main() is safe; init() only applies MC2_LOG.
//  * MC2_EVENT writes exactly "[TAG vN] " + body + "\n" (or "[TAG] " + body + "\n" for _NOVER) on the
//    FILE* the replaced printf/fprintf used, in one fwrite, with no decoration. The smoke and bench
//    markers ([MISSION], [AUTOEXIT], [STATEHASH], [BENCH]) are events, so their bytes do not change.
//    Call sites keep their own fflush() where the old code had one.
//  * Nothing here throws. STOP, Fatal and the OpenGL error report are not routed through it.
//
// Ours, not the remaster's: with MC2_LOG unset everything stays at info, on the real stdout and stderr
// (the remaster sends both to NUL then), so there is no "live" switch; and there is no crash sink, as
// gos_logfile.cpp already copies both streams into mc2.log. Stream::Dbg is stderr.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "mclib/mc2format.h"

namespace mc2::log {

enum class Level : uint8_t { Trace, Debug, Info, Warn, Error, Fatal, Off };
enum class Cat : uint8_t { Core, Io, Render, Vk, Gl, Terrain, Water, Mech, Veg, Ai, Sim,
                           Ui, Audio, Net, Shader, Perf, Smoke, Assets, Editor, Count };
// Err/Out: the process stderr/stdout. Dbg: stderr (the remaster's goes to OutputDebugStringA on
// Windows; nothing here writes to it yet).
enum class Stream : uint8_t { Err, Out, Dbg };

inline constexpr size_t kCatCount = static_cast<size_t>(Cat::Count);

// CMake may define MC2_LOG_MIN_LEVEL (0..6) to turn sites below it into dead code.
#ifdef MC2_LOG_MIN_LEVEL
inline constexpr Level kMinLevel = Level(MC2_LOG_MIN_LEVEL);
#else
inline constexpr Level kMinLevel = Level::Trace;
#endif

namespace detail {
#define MC2LOG_T3 Level::Info, Level::Info, Level::Info
#define MC2LOG_B3 true, true, true
inline constinit std::atomic<Level> g_threshold[kCatCount] = {
    MC2LOG_T3, MC2LOG_T3, MC2LOG_T3, MC2LOG_T3, MC2LOG_T3, MC2LOG_T3, Level::Info};
inline constinit std::atomic<bool> g_eventOn[kCatCount] = {
    MC2LOG_B3, MC2LOG_B3, MC2LOG_B3, MC2LOG_B3, MC2LOG_B3, MC2LOG_B3, true};
#undef MC2LOG_T3
#undef MC2LOG_B3
inline constinit std::atomic<bool> g_decorate{false};
inline constinit std::atomic<int> g_topicCount{0};
static_assert(kCatCount == 19, "update the constinit initialiser lists");
}  // namespace detail

// The whole cost of a disabled site: one relaxed load and a compare.
inline bool enabled(Cat c, Level l) noexcept {
    return l >= detail::g_threshold[static_cast<size_t>(c)].load(std::memory_order_relaxed);
}
// Events are on by default; only "cat:off" in MC2_LOG turns a category's events off.
inline bool eventEnabled(Cat c) noexcept {
    return detail::g_eventOn[static_cast<size_t>(c)].load(std::memory_order_relaxed);
}
bool topicEnabled(Cat c, std::string_view topic) noexcept;   // "terrain=indirect+surface"

const char* catName(Cat c) noexcept;
const char* levelName(Level l) noexcept;

// ---- MC2_LOG (pure parsing, unit tested) -----------------------------------------------------------
// A value with no ':' or '=' (such as "1") changes nothing. Otherwise a comma list of
//     cat:level | cat=level | cat=topic[+topic...]      (cat may be '*')
// A level of "off" also turns off that category's MC2_EVENTs.
struct ParsedSpec {
    bool isSpec = false;   // contained ':' or '='
    int errors = 0;        // tokens ignored as invalid
    bool levelSet[kCatCount] = {};
    Level level[kCatCount] = {};
    bool eventOff[kCatCount] = {};
    struct Topic {
        Cat cat;
        std::string name;
    };
    std::vector<Topic> topics;
};
ParsedSpec parseSpec(std::string_view spec);   // never throws
void setSpec(std::string_view spec);           // parse and apply
// Reads MC2_LOG and MC2_LOG_DECORATE (gate rows) and applies them. Call early in main().
void init() noexcept;
// Back to the defaults: every category at info, events on, no topics, no decoration (tests).
void resetForTest() noexcept;

// ---- sinks -----------------------------------------------------------------------------------------
// One fwrite per line; `line` includes its newline.
void writeRaw(Stream s, std::string_view line) noexcept;
// A free-form line: "[level cat] " only when MC2_LOG_DECORATE=1, then text and '\n'.
void write(Cat c, Level l, Stream s, std::string_view text, const std::source_location& loc) noexcept;
// Test hook: route a stream to a given FILE* (nullptr restores stdout/stderr).
void setStreamOverrideForTest(Stream s, std::FILE* f) noexcept;

// ---- rate limit / once -----------------------------------------------------------------------------
bool allowRate(uint64_t siteKey, double perSecond) noexcept;
bool allowRateAt(uint64_t siteKey, double perSecond, int64_t nowNs) noexcept;   // injectable clock
bool allowOnce(uint64_t siteKey) noexcept;
inline uint64_t siteKey(const std::source_location& l) noexcept {
    return (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(l.file_name())) * 1099511628211ull) ^
           (static_cast<uint64_t>(l.line()) << 20) ^ l.column();
}
// Frame counter for MC2_LOG_EVERY_N_FRAMES: gameosmain.cpp calls tickFrame once per frame.
void tickFrame() noexcept;
uint64_t frameNumber() noexcept;

// The formatters live out of line in mc2log.cpp; a call site only builds its argument list.
void vlog(Cat c, Level l, Stream s, const std::source_location& loc, std::string_view fmt,
          mc2::fmt::ArgList args) noexcept;
void vevent(Stream s, std::string_view tag, int ver, std::string_view fmt, mc2::fmt::ArgList args) noexcept;

// ---- compile-time-checked free-form API ------------------------------------------------------------
template <class... A>
void logFmt(Cat c, Level l, Stream s, const std::source_location& loc, mc2::fmt::format_string<A...> f,
            const A&... a) noexcept {
    const auto store = mc2::fmt::makeArgs(a...);
    vlog(c, l, s, loc, f.get(), store.list());
}

// ---- runtime format strings: never fail, a bad template is reported in the line ---------------------
template <class... A>
void logRuntime(Cat c, Level l, Stream s, const std::source_location& loc, std::string_view tmpl,
                const A&... a) noexcept {
    const auto store = mc2::fmt::makeArgs(a...);
    vlog(c, l, s, loc, tmpl, store.list());
}

// ---- structured events -----------------------------------------------------------------------------
template <size_t N>
struct Lit {
    char v[N];
    consteval Lit(const char (&s)[N]) {
        for (size_t i = 0; i < N; ++i) v[i] = s[i];
    }
};
// Writes "[TAG vVER] " + body + "\n" in one writeRaw; Ver < 0 writes "[TAG] ".
template <Lit Tag, int Ver, class... A>
void event(Stream s, mc2::fmt::format_string<A...> f, const A&... a) noexcept {
    const auto store = mc2::fmt::makeArgs(a...);
    vevent(s, std::string_view(Tag.v, sizeof(Tag.v) - 1), Ver, f.get(), store.list());
}

}  // namespace mc2::log

// ---- macros: the check runs BEFORE the format string and arguments are evaluated --------------------
#define MC2_LOG_IMPL_(stream, cat, lvl, ...)                                                  \
    do {                                                                                      \
        if constexpr (::mc2::log::Level::lvl >= ::mc2::log::kMinLevel) {                      \
            if (::mc2::log::enabled(::mc2::log::Cat::cat, ::mc2::log::Level::lvl))            \
                ::mc2::log::logFmt(::mc2::log::Cat::cat, ::mc2::log::Level::lvl,              \
                                   ::mc2::log::Stream::stream,                                \
                                   std::source_location::current(), __VA_ARGS__);             \
        }                                                                                     \
    } while (0)
#define MC2_LOG(cat, lvl, ...)     MC2_LOG_IMPL_(Err, cat, lvl, __VA_ARGS__)
#define MC2_LOG_OUT(cat, lvl, ...) MC2_LOG_IMPL_(Out, cat, lvl, __VA_ARGS__)
#define MC2_LOG_DBG(cat, lvl, ...) MC2_LOG_IMPL_(Dbg, cat, lvl, __VA_ARGS__)

// A runtime (non-literal) template: MC2_LOGV(cat, lvl, templateStringView, args...)
#define MC2_LOGV(cat, lvl, ...)                                                               \
    do {                                                                                      \
        if constexpr (::mc2::log::Level::lvl >= ::mc2::log::kMinLevel) {                      \
            if (::mc2::log::enabled(::mc2::log::Cat::cat, ::mc2::log::Level::lvl))            \
                ::mc2::log::logRuntime(::mc2::log::Cat::cat, ::mc2::log::Level::lvl,          \
                                       ::mc2::log::Stream::Err,                               \
                                       std::source_location::current(), __VA_ARGS__);         \
        }                                                                                     \
    } while (0)

#define MC2_LOG_ONCE(cat, lvl, ...)                                                           \
    do {                                                                                      \
        static ::std::atomic<bool> mc2LogOnce_{false};                                        \
        if (::mc2::log::enabled(::mc2::log::Cat::cat, ::mc2::log::Level::lvl) &&              \
            !mc2LogOnce_.exchange(true, ::std::memory_order_relaxed))                         \
            MC2_LOG(cat, lvl, __VA_ARGS__);                                                   \
    } while (0)

#define MC2_LOG_EVERY(cat, lvl, hz, ...)                                                      \
    do {                                                                                      \
        if (::mc2::log::enabled(::mc2::log::Cat::cat, ::mc2::log::Level::lvl) &&              \
            ::mc2::log::allowRate(::mc2::log::siteKey(std::source_location::current()), (hz)))\
            MC2_LOG(cat, lvl, __VA_ARGS__);                                                   \
    } while (0)

#define MC2_LOG_EVERY_N_FRAMES(cat, lvl, n, ...)                                              \
    do {                                                                                      \
        if (::mc2::log::enabled(::mc2::log::Cat::cat, ::mc2::log::Level::lvl) &&              \
            (static_cast<uint64_t>(n) == 0 ||                                                 \
             ::mc2::log::frameNumber() % static_cast<uint64_t>(n) == 0))                      \
            MC2_LOG(cat, lvl, __VA_ARGS__);                                                   \
    } while (0)

#define MC2_LOG_TOPIC(cat, topic, lvl, ...)                                                   \
    do {                                                                                      \
        if (::mc2::log::topicEnabled(::mc2::log::Cat::cat, (topic)))                          \
            MC2_LOG(cat, lvl, __VA_ARGS__);                                                   \
    } while (0)

// Structured lines. tag is a string literal, ver an int literal (_NOVER for the unversioned tags we
// have: [MISSION], [BENCH], ...). Events skip the level filter and obey only the category switch.
// The stream matches the replaced call: Err for fprintf(stderr), Out for printf.
#define MC2_EVENT_IMPL_(stream, cat, tag, ver, ...)                                           \
    do {                                                                                      \
        if (::mc2::log::eventEnabled(::mc2::log::Cat::cat))                                   \
            ::mc2::log::event<tag, ver>(::mc2::log::Stream::stream, __VA_ARGS__);             \
    } while (0)
#define MC2_EVENT(cat, tag, ver, ...)      MC2_EVENT_IMPL_(Err, cat, tag, ver, __VA_ARGS__)
#define MC2_EVENT_OUT(cat, tag, ver, ...)  MC2_EVENT_IMPL_(Out, cat, tag, ver, __VA_ARGS__)
#define MC2_EVENT_NOVER(cat, tag, ...)     MC2_EVENT_IMPL_(Err, cat, tag, -1, __VA_ARGS__)
#define MC2_EVENT_NOVER_OUT(cat, tag, ...) MC2_EVENT_IMPL_(Out, cat, tag, -1, __VA_ARGS__)
