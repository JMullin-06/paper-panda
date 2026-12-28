#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <SDL3/SDL.h>
#include <string>
#include <string_view>

namespace pp {

// Placeholder icon (glow + sword silhouette, tinted per ability). Also used by
// the discovery sequence.
void drawAbilityIcon(Renderer& r, const Camera& cam, std::string_view abilityId, SDL_FPoint center,
                     float time, float scale = 1.f);

// A collectible placed in a map (Tiled class "AbilityPickup", string property
// "ability"). Collecting it permanently unlocks that ability.
class AbilityPickup {
  public:
    AbilityPickup(std::string abilityId, SDL_FPoint feet)
        : abilityId_(std::move(abilityId)), feet_(feet) {}

    void update(float dt) {
        time_ += dt;
    }
    void collect() {
        collected_ = true;
    }
    bool collected() const {
        return collected_;
    }
    const std::string& abilityId() const {
        return abilityId_;
    }

    // Generous pickup area so grabbing it never feels fiddly.
    SDL_FRect bounds() const {
        return {feet_.x - 14.f, feet_.y - 30.f, 28.f, 30.f};
    }

    void render(Renderer& r, const Camera& cam) const;

  private:
    std::string abilityId_;
    SDL_FPoint feet_;
    float time_ = 0.f;
    bool collected_ = false;
};

} // namespace pp