#pragma once
// Four-direction walking for the HUB: no gravity, just a small footprint at the feet that stops
// at anything solid.
#include <SDL3/SDL.h>
#include <functional>

namespace pp::hub {

class TopDownWalker {
  public:
    static constexpr float kSpeed = 120.f; // pixels per second, the same in every direction
    static constexpr float kHalfWidth = 9.f;
    static constexpr float kDepth = 10.f;

    enum class Facing { Down, Up, Side };
    using Blocked = std::function<bool(const SDL_FRect&)>;

    explicit TopDownWalker(SDL_FPoint feet) : feet_(feet) {}

    // `x` and `y` are -1, 0 or +1 (y: -1 is up). Each axis stops on its own, so you slide along
    // walls when walking diagonally.
    void update(float dt, int x, int y, const Blocked& blocked);
    void teleport(SDL_FPoint feet) {
        feet_ = feet;
    }

    SDL_FPoint feet() const {
        return feet_;
    }
    static SDL_FRect footprint(SDL_FPoint feet) {
        return {feet.x - kHalfWidth, feet.y - kDepth, 2.f * kHalfWidth, kDepth};
    }
    Facing facing() const {
        return facing_;
    }
    bool flipped() const { // side view facing left
        return flipped_;
    }
    bool moving() const {
        return moving_;
    }
    // Index into the HUB sprite sheet: down, up, side; three frames each, standing first.
    int frame() const;

  private:
    void slide(float dx, float dy, const Blocked& blocked);

    SDL_FPoint feet_;
    Facing facing_ = Facing::Down;
    bool flipped_ = false;
    bool moving_ = false;
    float walkTime_ = 0.f;
};

} // namespace pp::hub
