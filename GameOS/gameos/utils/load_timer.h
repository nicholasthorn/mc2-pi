#ifndef LOAD_TIMER_H
#define LOAD_TIMER_H

// Where the time goes when a mission loads (MC2_LOAD_TIMES=1,
// planning/future-features/MISSION-PRELOAD.md). The load is cut into stages,
// one after another, and within them the work that several stages share (file
// reads, inflating, image decoding, uploads...) is timed where it is done.
// Each moment counts once: a read inside a script compile is a read, not both.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace load_timer {

enum class Work : uint8_t
{
    Find,       // which folder or archive a name is in
    Read,       // bytes off the disk
    Inflate,    // zlib, from archives, packets and the texture cache
    Deflate,    // zlib, into the texture cache
    Decode,     // TGA, JPEG and KTX2 to pixels
    Upload,     // textures to GL, with their mips
    Script,     // the ABL compiler
    Count
};

constexpr size_t kWorks = static_cast<size_t>(Work::Count);

struct Total
{
    double seconds = 0.0;
    long calls = 0;
    int64_t bytes = 0;
};

struct Stage
{
    std::string name;
    double seconds = 0.0;
    std::array<Total, kWorks> work{};
};

// The arithmetic, with the time passed in.
class Recorder
{
public:
    void begin(std::string_view stage, double now);
    void stage(std::string_view name, double now);
    void enter(Work work, double now);
    void leave(double now, int64_t bytes);
    void end(double now);

    bool running() const { return running_; }
    const std::vector<Stage>& stages() const { return stages_; }
    double seconds() const;

private:
    void charge(double now);

    std::vector<Stage> stages_;
    std::vector<Work> open_;
    double since_ = 0.0;        // up to when `open_`'s innermost has been charged
    double stageStart_ = 0.0;
    bool running_ = false;
};

// The game's own load, on the thread that began it. All of these do nothing
// when MC2_LOAD_TIMES is off (begin() asks), and off that thread.
void begin(std::string_view stage);     // starts one, or goes on with the one running
void stage(std::string_view name);
void end();                             // logs the [LOADTIME] lines

class Scope
{
public:
    explicit Scope(Work work);
    ~Scope();
    void bytes(int64_t count) { bytes_ = count; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    bool on_;
    int64_t bytes_ = 0;
};

} // namespace load_timer

#endif
