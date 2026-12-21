#pragma once
// Tolerances and predicates for physics-based assertions.
#include "world/Level.hpp"

namespace pp::test {

// Box2D resolves contacts softly: a body at rest sinks into the floor by up to its "linear
// slop" (0.005 m in Box2D 3.1; x 32 px/m = 0.16 px). Measured on this project: a resting
// player's feet sit ~0.013 px inside the floor. Level::overlapsSolid is strict (any
// penetration > 0 counts), so "is the body embedded?" must ignore slop-sized penetration.
// 0.25 px = the 0.16 px linear slop plus a margin; anything deeper is a real tunnelling bug.
inline constexpr float kRestSlopPx = 0.25f;

// True if `body` is inside solid geometry by more than the resting-contact slop.
inline bool embeddedInSolid(const Level& level, SDL_FRect body, float slop = kRestSlopPx) {
    body.x += slop;
    body.y += slop;
    body.w -= 2.f * slop;
    body.h -= 2.f * slop;
    return level.overlapsSolid(body);
}


// Approximate penetration depth (px) of `body` into solid geometry: how far the box must be
// shrunk on every side before it stops overlapping. 0 means touching/clear. Capped at `cap`.
inline float penetrationDepth(const Level& level, const SDL_FRect& body, float cap = 16.f) {
    constexpr float kStep = 0.05f;
    float d = 0.f;
    while (d < cap && level.overlapsSolid({body.x + d, body.y + d, body.w - 2 * d, body.h - 2 * d})) d += kStep;
    return d;
}

} // namespace pp::test
