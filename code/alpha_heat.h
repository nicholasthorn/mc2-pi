#pragma once
// The alpha strike's heat (heat_model.h, the remaster's phase 1) on this
// build's clock. Theirs counts the ticks of a 30 Hz simulation; ours runs it
// only in VR, -bench and -deterministic, with no count (SIM-TICK.md), so a
// tick is a thirtieth of a second of mission time and a mech cools by the
// ticks that passed since its last update.
// planning/future-features/ALPHA-STRIKE.md. Pure: no engine headers.

#include "heat_model.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace mc2::heat {

// The tick a mission time falls in.
inline uint64_t ticksAt(float scenarioTime) {
    if (!(scenarioTime > 0.0f)) return 0;     // also NaN
    const double ticks = std::floor(static_cast<double>(scenarioTime) * ticksPerSecond);
    return ticks >= 1e18 ? uint64_t{1000000000000000000} : static_cast<uint64_t>(ticks);
}

// heat_model.h's State::tick, ticks times over: the loss per tick does not
// depend on the heat, so this is the same as calling it in a loop.
inline void coolFor(State& s, const Profile& p, uint64_t ticks) {
    if (ticks == 0 || s.heatMilli == 0) return;
    const int64_t perTick = int64_t{s.heatMilli} - dissipate(s.heatMilli, s.capacity, p.coolSeconds);
    const uint64_t needed = static_cast<uint64_t>((int64_t{s.heatMilli} + perTick - 1) / perTick);
    s.heatMilli = ticks >= needed ? 0 : static_cast<int32_t>(int64_t{s.heatMilli} - perTick * static_cast<int64_t>(ticks));
}

// A component's heat or sink value in whole lab points, truncated as the
// mech lab's integer sums do.
inline int labPoints(float value) {
    if (!std::isfinite(value) || value <= 0) return 0;
    return static_cast<int>(std::min(value, static_cast<float>(maxLabPoints)));
}

// The alpha flag of a tactical order, on the wire and in saves: attack method
// 3, unused by the 2001 code, means "ranged, alpha strike" (theirs does the
// same, tacorder_wire.h). Nothing for a combination that cannot be sent.
inline std::optional<int32_t> encodeMethod(int32_t method, bool alpha) {
    if (method < 0 || method > 2 || (alpha && method != 0)) return std::nullopt;
    return alpha ? 3 : method;
}
struct DecodedMethod {
    int32_t method;
    bool alpha;
};
inline DecodedMethod decodeMethod(int32_t wire) {
    return wire == 3 ? DecodedMethod{0, true} : DecodedMethod{wire, false};
}

} // namespace mc2::heat
