#pragma once
#include "core/Camera.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Renderer.hpp"
#include <SDL3/SDL.h>

namespace pp {

// Everything a Tiled platform object can specify.
struct PlatformSpec {
  SDL_FRect rect{};
  bool collapsing = false;
  // Moving platform: travels `offset` from its start and back, pausing `wait` seconds at each end.
  SDL_FPoint offset{0.f, 0.f};
  float speed = 60.f;  // average px/s
  float wait = 0.5f;
  // Collapsing platform.
  float delay = 0.6f;    // shake time after being stood on
  float respawn = 3.f;   // time gone before it returns
};

// A moving (kinematic) or collapsing (static, toggled) platform. The Box2D body
// is owned by the PhysicsWorld; destroy platforms before the world.
class Platform {
public:
  Platform(PhysicsWorld& world, const PlatformSpec& spec);

  // Per fixed step: beginTick() BEFORE the physics step, endTick() after it.
  void beginTick(float dt, bool riding, const SDL_FRect& playerBounds);
  void endTick();

  // True if the player is standing on it (call before anything moves).
  bool supports(const SDL_FRect& playerBounds, float playerVy) const;
  SDL_FPoint velocity() const { return vel_; }  // px/s, set by beginTick
  SDL_FPoint delta() const { return delta_; }   // movement during the last step
  SDL_FRect rect() const { return {pos_.x, pos_.y, size_.x, size_.y}; }

  void render(Renderer& r, const Camera& cam, float alpha) const;

private:
  enum class State { Idle, Shaking, Falling, Gone };

  SDL_FPoint pathPos(float t) const;

  bool collapsing_ = false;
  b2BodyId body_ = b2_nullBodyId;
  SDL_FPoint home_{}, offset_{}, size_{};
  SDL_FPoint pos_{}, prev_{}, vel_{}, delta_{};  // pos_/prev_ are top-left corners
  float speed_ = 60.f, wait_ = 0.5f, travel_ = 0.f;  // travel_ = seconds per leg
  float delay_ = 0.6f, respawn_ = 3.f;

  float time_ = 0.f;  // path clock
  float anim_ = 0.f;  // visual clock
  State state_ = State::Idle;
  float timer_ = 0.f;
  float fallOffset_ = 0.f, fallVy_ = 0.f;
};

}  // namespace pp