// groundcover.h -- render-only ground cover: stones from pebbles to boulders,
// grass tufts and small bushes round the camera (GROUND-DETAIL.md, layer a).
// Placement is mclib/ground_scatter.h; this draws it, instanced.
#pragma once

namespace ground_cover {

// options.cfg GroundCover: 0 off, 1 low (shorter reach, fewer items),
// 2 high
enum Level : long { Off = 0, Low = 1, High = 2 };

// The default for this build: the Pi and the Quest (GLES) get low
constexpr long defaultLevel ()
{
#ifdef MC2_GLES
	return Low;
#else
	return High;
#endif
}

void setLevel (long level);
long level ();

// In MC_TextureManager::renderLists, after the terrain, for each eye
void render ();

// When the map goes: drops the items and the GPU buffers
void shutdown ();

} // namespace ground_cover
