// code/vr_world_pick.cpp: what the VR pointer's ray meets in the battle
// (vr_world_pick.h). The geometry is GameOS/gameos/utils/world_pick.cpp
// (unit-tested); this file offers it the map, the units and the buildings.
//
// Points the game camera does not see cannot be picked, nor can ground outside the
// terrain window: nothing is drawn there, and the game only knows the window's tiles
// (Camera::inverseProject). Units out there are drawn, and picking one goes by its
// screen bounds, so they can.
#include "vr_world_pick.h"

#include <cstdio>

#include "utils/vr_controls.h"
#include "utils/vr_eye.h"
#include "utils/world_pick.h"

// legacy headers through the include path (-isystem), so the strict warnings
// report this file only
#include <mclib.h>
#include <camera.h>
#include <missiongui.h>
#include <mover.h>
#include <objmgr.h>
#include <terrain.h>

#include <gameos.hpp>

namespace vr_world_pick {

namespace {

float groundHeight(void* terrain, float x, float y)
{
    Terrain* land = static_cast<Terrain*>(terrain);
    // off the map there is no ground: getTerrainElevation would say 0 there,
    // and the ray would meet a flat plane beyond the edge
    const glm::vec3 position(x, y, 0.0f);
    if(!Terrain::IsValidTerrainPosition(position) || !land->isInWindow(position))
        return -1.0e6f;
    return land->getTerrainElevation(position);
}

bool panelAt(int x, int y, void* missionGui)
{
    return static_cast<MissionInterfaceManager*>(missionGui)->isOverPanel(x, y);
}

// On the tabletop: how much of the game's screen about its centre the
// interface leaves clear, which the game camera keeps the table inside
// (Camera::setCameraOrigin), so no point on the table shows under the panel,
// where picking it would click the panel; measured once a second, as buttons
// come and go, and at once for a new mission's camera or another resolution
void measureTableClear(Camera* camera, MissionInterfaceManager* missionGui)
{
    static int framesToMeasure = 0;
    if(!gos_GetVRTabletop() || !missionGui || !camera)
        return;
    const int width = Environment.screenWidth, height = Environment.screenHeight;
    if(--framesToMeasure > 0 && camera->vrTableClear.measuredOn(width, height))
        return;
    framesToMeasure = 60;
    const float radius = vr_eye::clearRadius(width, height, panelAt, missionGui);
    if(radius != camera->vrTableClear.radius && gos_VRPickLog())
        printf("[VR] the interface leaves %.0f pixels clear about the screen's centre\n", radius);
    camera->vrTableClear = {radius, width, height};
}

// a phone's tabletop: the finger is on the interface drawn over the battle
bool fingerOnInterface(MissionInterfaceManager* missionGui)
{
    float x = 0.0f, y = 0.0f;
    return gos_GetVRTouchPoint(&x, &y) && missionGui
            && missionGui->isOverInterface(static_cast<long>(x * static_cast<float>(Environment.screenWidth)),
                    static_cast<long>(y * static_cast<float>(Environment.screenHeight)));
}

void offerUnits(world_pick::Nearest& nearest, GameObjectManager* objects)
{
    // the smallest unit sphere: a medium mech's (half of 10 to 12 m, times
    // 1.2), about 7 m. Small units at their own size were hard to hit. The
    // nearest sphere along the ray wins, so a big one does not hide a unit
    // in front of it.
    const float kMinPickRadius = 30.0f * 1.2f;
    for(long i = 0; i < objects->getNumMovers(); i++) {
        MoverPtr mover = objects->getMover(i);
        if(!mover || !mover->getExists() || mover->isDestroyed())
            continue;
        // a sphere about the box the unit's selection box is projected from,
        // so the point the game's picking gets is on the unit whatever its
        // size or height: power armour, a copter in flight. Without a box: a
        // mech is 10 to 12 m tall, a vehicle about 4 m (0.2 m a world unit).
        float centre[3] = {0.0f, 0.0f, 0.0f};
        float radius = 0.0f;
        AppearancePtr appearance = mover->getAppearance();
        glm::vec3 corner0, corner1;
        // (an empty box, never filled from a shape, would aim at the feet)
        if(appearance && appearance->worldSelectBox(corner0, corner1) && corner0.z != corner1.z) {
            const float lo[3] = {corner0.x, corner0.y, corner0.z};
            const float hi[3] = {corner1.x, corner1.y, corner1.z};
            // no smaller than a mech's sphere (above): infantry, power armour
            // and light vehicles are as easy to point at as a medium mech,
            // and the aim point is still the box's centre
            vr_controls::boxPickSphere(lo, hi, kMinPickRadius, centre, radius);
        } else {
            const float halfHeight = mover->isMech() ? 30.0f : 12.0f;
            const glm::vec3 position = mover->getPosition();
            centre[0] = position.x;
            centre[1] = position.y;
            centre[2] = position.z + halfHeight;
            radius = halfHeight * 1.2f;
            if(radius < kMinPickRadius)
                radius = kMinPickRadius;
        }
        nearest.unit(centre, radius);
    }
}

// a ray meeting a wall must stop there, or the point it picks is the ground
// behind, off the building on the game camera's screen. What the game's picking
// skips (trees, rock clumps) does not stop it either.
void offerBuildings(world_pick::Nearest& nearest, GameObjectManager* objects, const glm::vec3& origin,
        const glm::vec3& direction)
{
    const long maxObjects = objects->getMaxObjects();
    for(long handle = 1; handle <= maxObjects; handle++) {
        GameObjectPtr obj = objects->get(handle);
        if(!obj || !obj->getExists() || obj->isMover() || obj->isDestroyed() || obj->getObjectClass() == TREE
                || obj->getDamageLevel() == 36000000)
            continue;
        AppearancePtr appearance = obj->getAppearance();
        float distance = 0.0f;
        glm::vec3 aimAt;
        if(appearance && appearance->canBeSeen() && appearance->worldRayHit(origin, direction, distance, aimAt))
            nearest.shape(distance, &aimAt.x);
    }
}

}  // namespace

void pick(const Scene& scene)
{
    measureTableClear(scene.camera, scene.missionGui);
    float position[3], orientation[4];
    if(!gos_GetVRPointerRay(position, orientation))
        return;
    glm::vec3 origin, direction;
    float unitsPerMetre = 1.0f;
    // a finger on the interface picks nothing, and the mouse stays under it
    if(fingerOnInterface(scene.missionGui) || !scene.camera || !scene.terrain
            || !scene.camera->vrRayToWorld(position, orientation, origin, direction, unitsPerMetre)) {
        gos_SetVRWorldPointer(false, 0.0f, 0.0f, 0.0f);
        return;
    }

    world_pick::Nearest nearest(&origin.x, &direction.x);
    nearest.ground(groundHeight, scene.terrain);
    offerUnits(nearest, scene.objects);
    offerBuildings(nearest, scene.objects, origin, direction);
    const world_pick::Hit& hit = nearest.hit();

    const glm::vec3 target(hit.point[0], hit.point[1], hit.point[2]);
    Stuff::Vector4D screen(0.0f, 0.0f, 0.0f, 0.0f);
    // in front: a hand pointing away from where the head looks would mirror
    const bool onScreen = hit.met && scene.camera->isInFront(target) && scene.camera->projectZ(target, screen);
    // the pick about once a second (gos_VRPickLog: MC2_XR_PICK_LOG=1)
    static int logCount = 0;
    if(gos_VRPickLog() && (logCount++ % 72) == 0) {
        const glm::vec3 camera = scene.camera->getPosition();
        printf("[VR] pick: ray (%.0f %.0f %.0f) dir (%.2f %.2f %.2f), %s at %.0f -> (%.0f %.0f %.0f), screen %s (%.0f %.0f z %.3f w %.5f of %ld x %ld), camera looks at (%.0f %.0f %.0f)\n",
                origin.x, origin.y, origin.z, direction.x, direction.y, direction.z, hit.met ? "hit" : "no hit",
                hit.distance, target.x, target.y, target.z, onScreen ? "on" : "off", screen.x, screen.y, screen.z,
                screen.w, static_cast<long>(Environment.screenWidth), static_cast<long>(Environment.screenHeight),
                camera.x, camera.y, camera.z);
    }
    if(!onScreen) {
        gos_SetVRWorldPointer(false, 0.0f, 0.0f, 0.0f);
        return;
    }
    // the unit a click here is on, found by the game's own rule on its screen, from
    // where the units have just been drawn: the same one as the interface would
    // find on its next step, and still it when the click comes later than that
    const MoverPtr unit = scene.objects->findUnitByMouse(float2long(screen.x), float2long(screen.y), turn);
    gos_SetVRWorldPointer(true, screen.x / static_cast<float>(Environment.screenWidth),
            screen.y / static_cast<float>(Environment.screenHeight), hit.shown / unitsPerMetre, &target.x,
            unit ? static_cast<int>(unit->getHandle()) : 0);
}

}  // namespace vr_world_pick
