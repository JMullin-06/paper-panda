#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"
#include <SDL3/SDL.h>
#include <string>

namespace pp {

// A permanent pickup placed in a map. A HeartContainer (class "HeartContainer")
// adds 1 max health; a Relic (class "Relic", string property "id") is a collectible
// described in items.json. The object's point is its center.
class Collectible {
public:
  enum class Kind { Heart, Relic };

  Collectible(Kind kind, int objectId, std::string key, SDL_FPoint center)
      : kind_(kind), id_(objectId), key_(std::move(key)), center_(center) {}

  Kind kind() const { return kind_; }
  int objectId() const { return id_; }
  const std::string& key() const { return key_; }  // relic id (empty for hearts)

  void update(float dt) { time_ += dt; }
  void collect() { collected_ = true; }
  bool collected() const { return collected_; }
  SDL_FRect bounds() const { return {center_.x - 12.f, center_.y - 12.f, 24.f, 24.f}; }
  SDL_FPoint center() const { return center_; }

  void render(Renderer& r, const Camera& cam) const;

private:
  Kind kind_;
  int id_;
  std::string key_;
  SDL_FPoint center_;
  float time_ = 0.f;
  bool collected_ = false;
};

}  // namespace pp