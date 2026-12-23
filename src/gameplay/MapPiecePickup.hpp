#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <SDL3/SDL.h>

namespace pp {

class Level;

// Placeholder icon (a torn parchment with a dotted route). Also used by the reward panel.
void drawMapPieceIcon(Renderer& r, const Camera& cam, SDL_FPoint center, float time);

// The map piece an island boss drops: it pops up, falls to the ground and waits to be collected.
class MapPiecePickup {
  public:
    explicit MapPiecePickup(SDL_FPoint feet) : feet_(feet) {}

    void update(float dt, const Level& level);
    // Not collectable for a moment, so the drop is seen even if you are standing on the boss.
    bool ready() const { return time_ >= 0.6f; }
    SDL_FPoint feet() const { return feet_; }
    SDL_FRect bounds() const { return {feet_.x - 14.f, feet_.y - 30.f, 28.f, 30.f}; }
    void render(Renderer& r, const Camera& cam) const;

  private:
    SDL_FPoint feet_;
    float vy_ = -260.f;
    float time_ = 0.f;
};

} // namespace pp
