// groundcover.h -- render-only ground cover: stones from pebbles to boulders,
// grass tufts and small bushes round the camera (GROUND-DETAIL.md, layer a).
// Placement is mclib/ground_scatter.h; this draws it, instanced. The setting
// is render_options' GroundCover (off, low, high).
#pragma once

namespace ground_cover {

// In MC_TextureManager::renderLists, after the terrain, for each eye
void render ();

// When the map goes: drops the items and the GPU buffers
void shutdown ();

} // namespace ground_cover
