#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <SDL3/SDL.h>
#include <algorithm>

namespace pp {

// A flag the player touches to move the respawn point. Position is the base
// of the pole (feet position).
class Checkpoint {
  public:
    explicit Checkpoint(SDL_FPoint feet) : feet_(feet) {}

    SDL_FPoint feet() const {
        return feet_;
    }
    SDL_FRect trigger() const {
        return {feet_.x - 16.f, feet_.y - 56.f, 32.f, 56.f};
    }
    bool active() const {
        return active_;
    }
    void setActive(bool a) {
        if (a && !active_)
            pulse_ = 0.6f;
        active_ = a;
    }

    void update(float dt) {
        time_ += dt;
        pulse_ = std::max(0.f, pulse_ - dt);
    }
    void render(Renderer& r, const Camera& cam) const;

  private:
    SDL_FPoint feet_;
    bool active_ = false;
    float time_ = 0.f;
    float pulse_ = 0.f; // activation glow
};

} // namespace pp