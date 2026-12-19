// mclib/impact_decals.h
//
// Impact decals (ImpactDecals, planning/future-features/GRAPHICS-TERRAIN.md
// item 2): scorch and blast marks where weapons hit the ground. Render-only:
// this is the pool and the art, with no GL and no game state; the game's
// hooks and drawing are in code/impactdecals.cpp.
//
// Variation (rotation, which variant) comes from a hash, never the game's
// random numbers, so a -deterministic run plays out the same with decals on.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace mc2::impact_decals {

enum class Kind : uint8_t { Laser, Ballistic, Ppc, Missile, Blast };
inline constexpr int kKinds = 5;

// The remaster's sizes and lives, per kind: length and width in world units
// for the smallest hit, the length the biggest reaches, and the life.
struct KindSpec {
    float length;
    float maxLength;
    float width;   // as a share of the length: 1 round, under 1 a streak
    float life;    // seconds
};
const KindSpec& spec(Kind k);

// A hit as the game reports it. strength is 0..1 within the kind (missile
// damage, blast radius) and picks the size between length and maxLength.
struct Impact {
    float x = 0.0f, y = 0.0f;
    Kind kind = Kind::Ballistic;
    float strength = 0.0f;
};

struct Decal {
    float x = 0.0f, y = 0.0f;
    float length = 0.0f;   // world units, along the angle
    float width = 0.0f;
    float angle = 0.0f;    // radians
    float born = 0.0f;     // seconds, the time it was made or last refreshed
    float life = 0.0f;     // 0: a free slot
    Kind kind = Kind::Ballistic;
    uint8_t variant = 0;   // 0 or 1
    uint32_t generation = 0;  // changes whenever the slot's shape changes
    float baseLength = 0.0f;
};

// The game's events as marks (code/impactdecals.cpp):
// a shot's strength: a missile's size by its damage, 0 for the other kinds
float shotStrength(Kind k, float damage);
// an explosion by its damage radius (wu): a missile scorch below 20, a blast
// above (40 to 80 wu across); x and y are left 0
Impact explosionMark(float radius);
// a stock bug creates some explosions at the world's origin (an open question
// whether it stays as shipped): no mark there; the explosion is left as it is
bool atOrigin(float x, float y);

// Full for 70% of the life, then fades to 0; 0 once over.
float opacity(const Decal& d, float now);
// 1 when new, to 0 at kHotSeconds: a faint glow while hot
inline constexpr float kHotSeconds = 3.0f;
float heat(const Decal& d, float now);

// A 32-bit hash of a point and a count, for rotation and variant.
uint32_t hash(float x, float y, uint32_t n);

// A fixed ring of decals. A new hit takes a free (or expired) slot, else the
// one with the least life left. A hit within half a radius of a live decal of
// the same kind refreshes it and grows it, up to kMaxGrow times its first size.
inline constexpr float kMaxGrow = 1.6f;
inline constexpr float kGrowStep = 1.15f;

class Pool {
public:
    Pool() = default;
    explicit Pool(int capacity) { resize(capacity); }
    void resize(int capacity);  // empties it
    int capacity() const { return static_cast<int>(slots_.size()); }
    // the slot used; none with no capacity
    std::optional<int> add(const Impact& hit, float now);
    const std::vector<Decal>& slots() const { return slots_; }
    bool live(int i, float now) const;

private:
    std::vector<Decal> slots_;
    uint32_t count_ = 0;
};

// The art: a square RGBA atlas (0xAARRGGBB, rows top first) of kCells x
// kCells cells. Rows 0 and 1 hold the decals (atlasCell); the last row is
// left clear for footprints (planning/future-features/GROUND-DETAIL.md).
inline constexpr int kAtlasSize = 256;
inline constexpr int kCells = 4;
std::vector<uint32_t> makeAtlas();
// the cell (column, row) of a kind's variant
struct Cell { int col, row; };
Cell atlasCell(Kind k, int variant);

}  // namespace mc2::impact_decals
