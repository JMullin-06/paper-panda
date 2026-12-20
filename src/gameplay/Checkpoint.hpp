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
    Checkpoint(SDL_FPoint feet, int id) : feet_(feet), id_(id) {}
    int id() const {
        return id_;
    }
    // Used when a saved checkpoint is restored on level load (no activation glow).
    void restoreActive() {
        active_ = true;
    }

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
    int id_ = 0;
    bool active_ = false;
    float time_ = 0.f;
    float pulse_ = 0.f; // activation glow
};

} // namespace pp