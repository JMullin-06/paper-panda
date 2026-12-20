#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <SDL3/SDL.h>

namespace pp {

// A collectible coin (Tiled class "Coin", optional int property "value").
// The object's point is the coin's center. `objectId` is the Tiled object id,
// which identifies the coin in saved progress.
class Coin {
  public:
    Coin(int objectId, int value, SDL_FPoint center)
        : id_(objectId), value_(value), center_(center) {}

    int objectId() const {
        return id_;
    }
    int value() const {
        return value_;
    }
    void update(float dt) {
        time_ += dt;
    }
    void collect() {
        collected_ = true;
    }
    bool collected() const {
        return collected_;
    }
    SDL_FRect bounds() const {
        return {center_.x - 9.f, center_.y - 9.f, 18.f, 18.f};
    }

    void render(Renderer& r, const Camera& cam) const;

  private:
    int id_;
    int value_;
    SDL_FPoint center_;
    float time_ = 0.f;
    bool collected_ = false;
};

} // namespace pp