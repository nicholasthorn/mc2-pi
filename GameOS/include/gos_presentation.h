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

// Typing takes pointing at a drawn keyboard, so the game should not ask for it
// where it can help it. Not with MC2_VR_PATHS=1, whose player still sits at a
// keyboard, nor in a phone's flat game, which has the phone's own.
constexpr bool typingIsSlow(const Session& s)
{
    return s.headset || s.phoneTable;
}

}  // namespace mc2::presentation

#endif
