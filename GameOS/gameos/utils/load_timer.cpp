#include "load_timer.h"

#include "Gates/gate.h"
#include "mc2log.h"

#include <chrono>
#include <cstdio>

namespace load_timer {

static const char* workName(Work work)
{
    static constexpr std::array<const char*, kWorks> names =
        { "find", "read", "inflate", "deflate", "decode", "upload", "script" };
    return names[static_cast<size_t>(work)];
}

void Recorder::charge(double now)
{
    if (!open_.empty())
        stages_.back().work[static_cast<size_t>(open_.back())].seconds += now - since_;
    since_ = now;
}

void Recorder::begin(std::string_view name, double now)
{
    stages_.clear();
    open_.clear();
    running_ = true;
    since_ = stageStart_ = now;
    stages_.push_back({ std::string(name) });
}

void Recorder::stage(std::string_view name, double now)
{
    if (!running_)
        return;
    charge(now);
    stages_.back().seconds = now - stageStart_;
    stageStart_ = now;
    stages_.push_back({ std::string(name) });
}

void Recorder::enter(Work work, double now)
{
    if (!running_)
        return;
    charge(now);
    open_.push_back(work);
}

void Recorder::leave(double now, int64_t bytes)
{
    if (!running_ || open_.empty())
        return;
    charge(now);
    Total& total = stages_.back().work[static_cast<size_t>(open_.back())];
    total.calls++;
    total.bytes += bytes;
    open_.pop_back();
}

void Recorder::end(double now)
{
    if (!running_)
        return;
    charge(now);
    stages_.back().seconds = now - stageStart_;
    open_.clear();
    running_ = false;
}

double Recorder::seconds() const
{
    double sum = 0.0;
    for (const Stage& stage : stages_)
        sum += stage.seconds;
    return sum;
}

//---------------------------------------------------------------------------

static Recorder g_recorder;
static thread_local bool t_loads = false;   // this thread began the load

static double now()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

static bool running()
{
    return t_loads && g_recorder.running();
}

void begin(std::string_view name)
{
    if (!mc2::gate::get<"MC2_LOAD_TIMES">())
        return;
    if (running()) {
        g_recorder.stage(name, now());
        return;
    }
    t_loads = true;
    g_recorder.begin(name, now());
}

void stage(std::string_view name)
{
    if (running())
        g_recorder.stage(name, now());
}

static void logLine(const Stage& stage)
{
    std::string line;
    char part[96];
    double rest = stage.seconds;
    for (size_t i = 0; i < kWorks; i++) {
        const Total& total = stage.work[i];
        rest -= total.seconds;
        if (!total.calls)
            continue;
        snprintf(part, sizeof(part), " %s=%.1f/%ld/%lldK", workName(static_cast<Work>(i)), total.seconds * 1000.0,
                 total.calls, static_cast<long long>(total.bytes / 1024));
        line += part;
    }
    MC2_EVENT_NOVER_OUT(Perf, "LOADTIME", "{} ms={:.1f} other={:.1f}{}", stage.name, stage.seconds * 1000.0,
                        rest * 1000.0, line);
}

void end()
{
    if (!running())
        return;
    g_recorder.end(now());
    Stage total{ "total" };
    total.seconds = g_recorder.seconds();
    // <stage> ms=<all of it> other=<none of these> <work>=<ms>/<calls>/<KB>
    for (const Stage& stage : g_recorder.stages()) {
        logLine(stage);
        for (size_t i = 0; i < kWorks; i++) {
            total.work[i].seconds += stage.work[i].seconds;
            total.work[i].calls += stage.work[i].calls;
            total.work[i].bytes += stage.work[i].bytes;
        }
    }
    logLine(total);
    fflush(stdout);
}

Scope::Scope(Work work) : on_(running())
{
    if (on_)
        g_recorder.enter(work, now());
}

Scope::~Scope()
{
    if (on_)
        g_recorder.leave(now(), bytes_);
}

} // namespace load_timer
