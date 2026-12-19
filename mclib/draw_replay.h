// A frame that runs no tick draws what the last tick drew, from this frame's
// camera (SIM-TICK.md step 3a; the log is draw_replay_log.h, the engine side
// is at the end of msl.cpp). Mission::updatePass records each tick's object
// update and replays it on a frame part with no tick.
#pragma once

#include <cstdint>

namespace mc2::sim {

// True while a texture manager triangle count is recorded (addTriangle's
// fast check)
extern bool drawReplayCounting;
void drawReplayNoteTriangle(uint32_t nodeId, uint32_t flags);

void drawReplayBegin(long turn);
void drawReplayEnd();
// Draws the record again if it was made on this turn; false if there is none
bool drawReplayRun(long turn);
void drawReplayClear();

// Drawing between ticks (draw_blend.h, SIM-TICK.md step 3b): shapes drawn
// from now on are drawn at this alpha between the last two ticks; below 0,
// at the last tick
void drawReplaySetAlpha(float alpha);

} // namespace mc2::sim
