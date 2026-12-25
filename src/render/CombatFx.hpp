#pragma once
// Combat feedback drawing. Every shape has a dark edge and a light core so it reads against both
// the pale day sky and dusk.
#include "combat/Hit.hpp"
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <vector>

namespace pp::fx {

inline constexpr SDL_Color kEdge{42, 36, 48, 255};
inline constexpr SDL_Color kBlade{255, 250, 235, 255};
inline constexpr SDL_Color kFinisher{255, 214, 90, 255};  // the last hit of the combo
inline constexpr SDL_Color kTrailOut{255, 176, 60, 255};  // boomerang flying out
inline constexpr SDL_Color kTrailBack{90, 225, 255, 255}; // and homing back to you

// The crescent a sword swing has drawn so far, as points from its start to its leading end.
// It follows the aim in all eight directions and never leaves the strike area. `sweep` (+1 / -1)
// is which way round it turns; `progress` runs 0..1.
std::vector<SDL_FPoint> slashArc(const StrikeArea& area, int sweep, float progress);
void drawSlash(Renderer& r, const Camera& cam, const StrikeArea& area, int sweep, float progress,
               bool finisher);

// A short burst where a hit lands, stretched along the way the target was struck.
struct Impact {
    static constexpr float kDuration = 0.12f;
    SDL_FPoint pos{};
    SDL_FPoint dir{1.f, 0.f}; // unit length
    float time = 0.f;

    bool done() const {
        return time >= kDuration;
    }
};

// The unit direction of a knockback; `{1, 0}` if there is none.
SDL_FPoint hitDirection(SDL_FPoint knockback);
void drawImpact(Renderer& r, const Camera& cam, const Impact& impact);

// A ring that closes on the player as the boomerang is caught; `progress` runs 0..1.
void drawCatchRing(Renderer& r, const Camera& cam, SDL_FPoint center, float progress);

} // namespace pp::fx
