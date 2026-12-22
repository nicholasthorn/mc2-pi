// code/statelog.h -- the mission's gameplay state, written out each tick so
// that two runs can be compared (MC2_STATE_LOG=<file>, off when unset).
//
// scripts/restore_compare.py runs a mission straight through and again with a
// save and a load in the middle, and names the first field and tick that
// differ. The key is the mission clock in ticks, which a save keeps and the
// turn counter does not. What only draws, sounds or is an interface's is left
// out. While the log is on, each tick starts from its own random seed: a load
// uses up random numbers, and without this everything after would differ.
#pragma once

#include <string_view>

namespace mc2::statelog {

// At the start of a tick, before the timers and brains run.
void tickStarts();

// Writes the state. `point` says when: "tick" where a save is taken, and
// "loaded" at the end of a load, to set against the same tick's.
void write(std::string_view point);

} // namespace mc2::statelog
