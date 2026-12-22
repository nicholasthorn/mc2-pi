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
    bool tabletop = false;      // the battle is on a table now, headset or phone
};

// Ask for the one that drives the decision at hand, not for the device.
struct View {
    // Meshes go to the GPU and are transformed as they are drawn, so that each
    // eye sees them from its own pose.
    bool gpuMeshes = false;
    // Every texture is minified, so the interface's have mipmaps too.
    bool interfaceMipmaps = false;
    // The whole round terrain window is drawn, with what stands on it, as an
    // eye can look anywhere. More than the game camera sees, so what a player
    // can select there needs Camera::seesForGame as well.
    bool wholeWindow = false;
    // The ground fades out before that window's edge. Not on the tabletop: the
    // fade goes to the fog colour, a misty ring over the room.
    bool edgeFade = false;
    // The player looks from their own eyes: a wide view at any pitch, with a
    // horizon. On the tabletop too, though the game camera does not follow the
    // head there (gos_GetVRHead).
    bool trackedView = false;
    // The game camera's screen is not what the player sees, so what is drawn
    // on it to mark the world (the drag box) lies on the ground instead.
    bool groundOverlays = false;
    // The stick pans while a controller button holds Ctrl.
    bool stickPans = false;
    // Typing takes pointing at a drawn keyboard, so the game should not ask
    // for it where it can help it. Not in a phone's flat game, which has the
    // phone's own keyboard.
    bool typingIsSlow = false;
};

constexpr View viewFor(const Session& s)
{
    const bool tracked = s.headset || s.phoneTable;
    const bool vrPaths = tracked || s.forcedPaths;
    View view;
    view.gpuMeshes = vrPaths;
    view.interfaceMipmaps = vrPaths;
    view.wholeWindow = vrPaths;
    view.edgeFade = vrPaths && !s.tabletop;
    // forced too: how a desktop tests them, with MC2_XR_POSE for the head
    view.trackedView = vrPaths;
    view.groundOverlays = vrPaths;
    view.stickPans = vrPaths;
    // not forced: that player still sits at a keyboard
    view.typingIsSlow = tracked;
    return view;
}

}  // namespace mc2::presentation

// Worked out from the session each time it is asked, so it is never behind a
// change of mode (the tabletop, a cut, a headset session that ends).
mc2::presentation::View gos_GetPresentation();

#endif
