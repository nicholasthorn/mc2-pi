// code/statelog.h -- the mission's gameplay state, written out each tick so
// that two runs can be compared (MC2_STATE_LOG=<file>, off when unset).
//
// scripts/restore_compare.py compares two such states. The key is the mission
// clock in ticks, which a save keeps and the turn counter does not. What only
// draws, sounds or is an interface's is left out. While the log is on, the
// random numbers start anew after each state: a load uses some up, and without
// this everything after it would differ. MC2_STATE_LOG_RESEED=0 only watches:
// the battle is then the one that is played without the log.
#pragma once

#include <string_view>

namespace mc2::statelog {

// Writes the state. `point` says when: "tick" where a save is taken, and
// "loaded" at the end of a load, to set against the same tick's.
void write(std::string_view point);

} // namespace mc2::statelog
