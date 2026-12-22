#ifndef GOS_PRESENTATION_H
#define GOS_PRESENTATION_H

// What the game is being shown on, and the separate decisions that follow from
// it (ARCHITECTURE-REFACTORING.md, phase 2). GL-free so it can be unit tested;
// gameos_graphics.cpp says what the session is.
namespace mc2::presentation {

struct Session {
    bool headset = false;       // an OpenXR session
    bool phoneTable = false;    // a phone's tabletop, through ARCore
    bool forcedPaths = false;   // MC2_VR_PATHS=1: a flat game, drawn the VR way
};

// The VR render paths (gos_IsVR).
constexpr bool drawsVRPaths(const Session& s)
{
    return s.headset || s.phoneTable || s.forcedPaths;
}

// A new save or variant starts with an unused name, so that OK works without
// typing. How the world is drawn has no say in it: with MC2_VR_PATHS=1 the
// player still sits at a keyboard.
constexpr bool suggestsNames(const Session& s)
{
    return s.headset || s.phoneTable;
}

}  // namespace mc2::presentation

#endif
