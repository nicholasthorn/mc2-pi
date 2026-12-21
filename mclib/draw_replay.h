// A frame that runs no tick draws what the last tick drew, from this frame's
// camera (SIM-TICK.md step 3a; the log is draw_replay_log.h, the engine side
// is at the end of msl.cpp). Mission::updatePass records each tick's object
// update and replays it on a frame part with no tick.
#pragma once

#include "math/glm_config.h"

#include <cstdint>

class TG_MultiShape;

namespace mc2::sim {

// True while a texture manager triangle count is recorded (addTriangle's
// fast check)
extern bool drawReplayCounting;
void drawReplayNoteTriangle(uint32_t nodeId, uint32_t flags);

// MC2_REPLAY_CHECK: true inside a shape transform, whose texture manager
// counts then go into its fingerprint (addTriangle's fast check)
extern bool drawReplayDigesting;
void drawReplayDigestCount(uint32_t nodeId, uint32_t flags);

// Once a frame, before its ticks: whether it runs one. A shape transformed
// on a tick outside the record, and not on the frames between, is not drawn
// on them: it is logged once ([REPLAY] ... outside the record)
void drawReplayFrameBegins(bool ticks);

void drawReplayBegin(long turn);
void drawReplayEnd();
// Draws the record again if it was made on this turn; false if there is none
bool drawReplayRun(long turn);
void drawReplayClear();
// MC2_REPLAY_CHECK: right after a tick's update, replays it and logs each
// shape type the replay made other texture counts or lighting for than the
// tick did ([REPLAYCHECK]); a frame with no tick would draw it wrongly.
// Changes no game state; the replay's counts only add room to draw.
bool drawReplayCheckOn();
void drawReplayCheck(long turn);

// Drawing between ticks (draw_blend.h, SIM-TICK.md step 3b): shapes drawn
// from now on are drawn at this alpha between the last two ticks; below 0,
// at the last tick. ticksDue: the ticks the frame runs, after its camera
// has followed its target (drawFollowShift)
void drawReplaySetAlpha(float alpha, int ticksDue);
// That alpha, for what is drawn between ticks outside a shape (shots)
float drawReplayAlpha();
// A camera following a shape, before the frame's ticks: the way from the
// shape's last tick's place to where it will be drawn (shape space)
glm::vec3 drawFollowShift(const TG_MultiShape* shape);

} // namespace mc2::sim
