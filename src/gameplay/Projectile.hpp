#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"
#include <SDL3/SDL.h>

namespace pp {

class Level;

// What an enemy asks the session to spawn.
struct ProjectileSpawn {
  SDL_FPoint pos;
  SDL_FPoint vel;  // px/s
  int damage;
  float size;      // square hitbox side
  float life;      // seconds
};

// A straight-flying shot. Dies on solid tiles, closed gates, and when its life runs out.
class Projectile {
public:
  explicit Projectile(const ProjectileSpawn& s)
      : pos_(s.pos), vel_(s.vel), size_(s.size), damage_(s.damage), life_(s.life) {}

  void update(float dt, const Level& level);
  void kill() { life_ = 0.f; }
  bool dead() const { return life_ <= 0.f; }
  int damage() const { return damage_; }
  SDL_FPoint pos() const { return pos_; }
  SDL_FRect rect() const { return {pos_.x - size_ * 0.5f, pos_.y - size_ * 0.5f, size_, size_}; }

  void render(Renderer& r, const Camera& cam) const;

private:
  SDL_FPoint pos_;
  SDL_FPoint vel_;
  float size_;
  int damage_;
  float life_;
};

}  // namespace pp