#ifndef VR_WORLD_PICK_H
#define VR_WORLD_PICK_H

// VR: the controller's ray picks in the world (VR plan, Phase 3), and on a phone's
// tabletop the finger does. The ray meets a unit, a building or the ground
// (utils/world_pick.h); that point, projected through the game camera, is where the
// mouse goes, so the game's own picking and orders work as they are.

class Camera;
class GameObjectManager;
class MissionInterfaceManager;
class Terrain;

namespace vr_world_pick {

// What the ray is cast into. The interface may be NULL; without a camera or a map
// nothing is picked.
struct Scene {
    Camera* camera;
    Terrain* terrain;
    GameObjectManager* objects;
    MissionInterfaceManager* missionGui;
};

// Answers gos_GetVRPointerRay with gos_SetVRWorldPointer. Once a drawn frame, after
// the world, so that the pointer follows the hand at the display's rate. The game
// takes a click with the answer it was made on (utils/pointer_latch.h).
void pick(const Scene& scene);

}  // namespace vr_world_pick

#endif  // VR_WORLD_PICK_H
