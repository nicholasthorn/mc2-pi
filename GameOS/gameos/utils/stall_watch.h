#ifndef STALL_WATCH_H
#define STALL_WATCH_H

// The stall watchdog's decisions (planning/future-features/STALL-DUMP.md):
// from the main loop's beat count, the time and whether the game is in the
// background, whether a stall begins or ends. Pure: the thread, the signal
// and the dump are gos_logfile.cpp's.

#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

namespace stall_watch {

enum class Event { none, stalled, over };

class Watch {
public:
    explicit Watch(double limitSeconds) : limit_(limitSeconds) {}

    bool on() const { return limit_ > 0.0; }

    // Once a second or so. A stall is reported once, when the count has not
    // moved for the limit; its end once, when it moves again. Time in the
    // background does not count: the main thread waits there on purpose.
    Event check(uint64_t beats, double now, bool background)
    {
        if (!started_ || beats != beats_) {
            const bool wasStalled = stalled_;
            started_ = true;
            beats_ = beats;
            stalled_ = false;
            if (wasStalled) {
                stalledSeconds_ = static_cast<long>(now - since_);
                since_ = now;
                return Event::over;
            }
            since_ = now;
            return Event::none;
        }
        if (background) {
            if (!stalled_)
                since_ = now;
            return Event::none;
        }
        if (on() && !stalled_ && now - since_ >= limit_) {
            stalled_ = true;
            return Event::stalled;
        }
        return Event::none;
    }

    // How long the stall that just ended lasted, in whole seconds.
    long stalledSeconds() const { return stalledSeconds_; }

private:
    double limit_;
    bool started_ = false;
    bool stalled_ = false;
    uint64_t beats_ = 0;
    double since_ = 0.0;
    long stalledSeconds_ = 0;
};

// The limit from MC2_STALL_SECONDS: unset, empty or not a number, 20 s; 0 (or
// less) off; at most an hour.
inline double limitFrom(std::string_view text)
{
    constexpr double kDefault = 20.0, kMost = 3600.0;
    if (text.empty())
        return kDefault;
    const std::string value(text);    // strtod wants the terminator
    char* end = nullptr;
    const double seconds = std::strtod(value.c_str(), &end);
    if (end == value.c_str() || *end)
        return kDefault;
    if (seconds <= 0.0)
        return 0.0;
    return seconds < kMost ? seconds : kMost;
}

} // namespace stall_watch

#endif // STALL_WATCH_H
