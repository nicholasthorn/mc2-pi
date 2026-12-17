// code/slider_notches.h
//
// The overlay screens' sliders stand on notches, so that the arrow keys and a
// shaky VR pointer land on round values (code/overlay_widgets.h draws them).
#pragma once

#include <algorithm>

namespace mc2::ui {

constexpr int notchCount(long lo, long hi, long step) { return static_cast<int>((hi - lo) / step); }
constexpr int notchOf(long v, long lo, long hi, long step) {
    return static_cast<int>(std::clamp((v - lo + step / 2) / step, 0L, (hi - lo) / step));
}
constexpr long valueAtNotch(int notch, long lo, long step) { return lo + notch * step; }

}  // namespace mc2::ui
