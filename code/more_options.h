// code/more_options.h
//
// What the MORE OPTIONS window (code/moreoptionsscreen.cpp) shows and does,
// apart from drawing it: the settings that the 2001 options screen has no
// control for, their ranges and texts, and which of them this device has
// (planning/future-features/OPTIONS-AND-PICKER.md).
#pragma once

#include "slider_notches.h"
#include "groundcover.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mc2::more_options {

// The settings as CPrefs and options.cfg hold them (the key after each).
struct Settings {
    long viewDistance = 50;     // FogPos, percent
    float scrollSpeed = 1.0f;   // ScrollSpeedMult; the remaster's default is 2
    float zoomSpeed = 1.0f;     // ZoomSpeedMult
    bool fullScreen = false;    // FullScreen
    long vsync = 1;             // VSync: 0 off, 1 on, 2 the remaster's "fast", on here
    int monitor = 0;            // DisplayNumber
    bool tabletop = false;      // VRTabletop
    long groundCover = ground_cover::defaultLevel();   // GroundCover: 0 off, 1 low, 2 high
};

// What this device and this run offer.
struct Device {
    bool desktopWindow = false;         // a window of its own, not a phone's or headset's screen
    bool headset = false;
    bool tabletop = false;              // a headset that can show the room
    bool vsyncForcedOff = false;        // MC2_VSYNC=0
    std::vector<std::string> monitors;  // their names, in DisplayNumber's order
};

enum class Row { ViewDistance, ScrollSpeed, ZoomSpeed, FullScreen, VSync, Monitor, Tabletop, GroundCover };

inline std::vector<Row> rows(const Device& d) {
    std::vector<Row> out{Row::ViewDistance, Row::ScrollSpeed, Row::ZoomSpeed};
    if (d.desktopWindow) out.push_back(Row::FullScreen);
    if (!d.headset) out.push_back(Row::VSync);
    if (d.desktopWindow && d.monitors.size() > 1) out.push_back(Row::Monitor);
    if (d.tabletop) out.push_back(Row::Tabletop);
    out.push_back(Row::GroundCover);
    return out;
}

constexpr std::string_view rowLabel(Row r) {
    switch (r) {
    case Row::ViewDistance: return "View distance";
    case Row::ScrollSpeed: return "Camera scroll speed";
    case Row::ZoomSpeed: return "Camera zoom speed";
    case Row::FullScreen: return "Display";
    case Row::VSync: return "Vertical sync";
    case Row::Monitor: return "Monitor";
    case Row::Tabletop: return "Tabletop view";
    case Row::GroundCover: return "Ground cover";
    }
    return {};
}

inline std::string rowHelp(Row r, const Device& d) {
    switch (r) {
    case Row::ViewDistance: return "How far off the ground and the units on it fade into the haze. Further takes more of the machine.";
    case Row::ScrollSpeed: return "How fast the camera moves over the map in a mission. 100% is the original speed.";
    case Row::ZoomSpeed: return "How fast the camera zooms in a mission. 100% is the original speed.";
    case Row::FullScreen: return "The game fills the monitor, or runs in a window.";
    case Row::VSync:
        return d.vsyncForcedOff ? "MC2_VSYNC=0 in the environment turns it off: start without it to choose here."
                                : "Waits for the monitor between frames. Off can tear the picture.";
    case Row::Monitor: return "The monitor the game opens on. This one applies the next time the game starts.";
    case Row::Tabletop:
        return "Shows the battle on a real table in the room, seen through the headset's cameras, instead of all round you.";
    case Row::GroundCover:
        return "Stones, grass and bushes on the ground near the camera, which show how big the mechs are. High reaches further and places more.";
    }
    return {};
}

// --- the sliders, in percent on notches (slider_notches.h)

struct Percent { long lo, hi, step; };

constexpr bool isSlider(Row r) { return r == Row::ViewDistance || r == Row::ScrollSpeed || r == Row::ZoomSpeed; }
constexpr Percent percentRange(Row r) { return r == Row::ViewDistance ? Percent{0, 100, 5} : Percent{50, 300, 25}; }

inline long percent(const Settings& s, Row r) {
    if (r == Row::ViewDistance) return s.viewDistance;
    return std::lround((r == Row::ZoomSpeed ? s.zoomSpeed : s.scrollSpeed) * 100.0f);
}
inline void setPercent(Settings& s, Row r, long value) {
    if (r == Row::ViewDistance) s.viewDistance = value;
    else (r == Row::ZoomSpeed ? s.zoomSpeed : s.scrollSpeed) = static_cast<float>(value) / 100.0f;
}

// --- the rest: one button for each choice

inline std::vector<std::string> choices(Row r, const Device& d) {
    if (r == Row::Monitor) {
        std::vector<std::string> out;
        for (const auto& name : d.monitors) out.push_back(std::to_string(out.size() + 1) + ": " + name);
        return out;
    }
    if (r == Row::FullScreen) return {"Window", "Full screen"};
    if (r == Row::VSync || r == Row::Tabletop) return {"Off", "On"};
    if (r == Row::GroundCover) return {"Off", "Low", "High"};
    return {};
}

// The choice as saved, whatever this device makes of it.
constexpr int savedChoice(const Settings& s, Row r) {
    switch (r) {
    case Row::FullScreen: return s.fullScreen ? 1 : 0;
    case Row::VSync: return s.vsync != 0 ? 1 : 0;
    case Row::Monitor: return s.monitor;
    case Row::Tabletop: return s.tabletop ? 1 : 0;
    case Row::GroundCover: return static_cast<int>(s.groundCover);
    default: return 0;  // a slider
    }
}

// Which choice is chosen here; nothing for none, as with a monitor that is not there.
inline std::optional<int> choice(const Settings& s, Row r, const Device& d) {
    const int saved = savedChoice(s, r);
    if (r == Row::VSync && d.vsyncForcedOff) return 0;
    if (r == Row::Monitor && (saved < 0 || saved >= static_cast<int>(d.monitors.size()))) return std::nullopt;
    return saved;
}
inline void choose(Settings& s, Row r, int pick) {
    if (r == Row::FullScreen) s.fullScreen = pick == 1;
    if (r == Row::Tabletop) s.tabletop = pick == 1;
    // a 2 is "on" already: it stays, for the remaster
    if (r == Row::VSync && savedChoice(s, r) != pick) s.vsync = pick;
    if (r == Row::Monitor) s.monitor = pick;
    if (r == Row::GroundCover) s.groundCover = pick;
}

constexpr bool usable(Row r, const Device& d) { return r != Row::VSync || !d.vsyncForcedOff; }

// DEFAULTS: the rows shown here that can be changed. A setting this device has
// no row for keeps what options.cfg says.
inline void resetToDefaults(Settings& s, const Settings& defaults, const Device& d) {
    for (const Row r : rows(d)) {
        if (!usable(r, d)) continue;
        if (isSlider(r)) setPercent(s, r, percent(defaults, r));
        else choose(s, r, savedChoice(defaults, r));
    }
}

// Whether the row is not at its default: its label is lit then.
inline bool changed(const Settings& s, const Settings& defaults, Row r) {
    return isSlider(r) ? percent(s, r) != percent(defaults, r) : savedChoice(s, r) != savedChoice(defaults, r);
}

// A camera speed from options.cfg, in the window's range; the original speed
// for one that is no speed (zero, negative, not a number).
inline float speedFromFile(float value) {
    constexpr Percent range = percentRange(Row::ScrollSpeed);
    if (!(value > 0.0f)) return 1.0f;
    return std::clamp(value, static_cast<float>(range.lo) / 100.0f, static_cast<float>(range.hi) / 100.0f);
}

}  // namespace mc2::more_options
