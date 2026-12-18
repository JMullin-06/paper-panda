#pragma once
#include "gameplay/Abilities.hpp"
#include "gameplay/PlayerConfig.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Animator.hpp"
#include <SDL3/SDL.h>

namespace pp {

class Player {
public:
  static constexpr float kSpriteSize = 32.f;

  Player(PhysicsWorld& world, const PlayerConfig& config, SDL_FPoint feet);
  ~Player();
  Player(const Player&) = delete;
  Player& operator=(const Player&) = delete;

  // Tick order: update() -> PhysicsWorld::step() -> postStep().
  void update(const InputManager& input, float dt);
  void postStep();
  void teleportToFeet(SDL_FPoint feet);

  // Interpolated between the last two physics states (alpha in [0,1)).
  SDL_FPoint renderCenter(float alpha) const;
  SDL_FPoint spritePosition(float alpha) const;  // top-left of the 32x32 sprite
  SDL_FRect bounds() const;  // collision AABB in pixels (current physics state)
  
  SDL_FPoint feet() const { return {pos_.x, pos_.y + halfHeight()}; }
  int frame() const { return animator_.frame(); }
  bool facingLeft() const { return facingLeft_; }
  bool grounded() const { return grounded_; }
  int airJumpsUsed() const { return airJumpsUsed_; }
  SDL_FPoint velocity() const { return vel_; }  // px/s, as of the last update()
  Abilities& abilities() { return abilities_; }
  const Abilities& abilities() const { return abilities_; }

private:
  float halfHeight() const { return cfg_.bodyHalfSegment + cfg_.bodyRadius; }
  bool touchingGround() const;

  PlayerConfig cfg_;
  Abilities abilities_;
  b2BodyId body_ = b2_nullBodyId;
  b2ShapeId shape_ = b2_nullShapeId;

  SDL_FPoint pos_{}, prev_{}, vel_{};  // body center, pixels
  Animator animator_;
  bool facingLeft_ = false;
  bool grounded_ = false;
  bool jumping_ = false;  // true while a jump is rising (enables the early-release cut)
  float coyote_ = 0.f;
  float jumpBuffer_ = 0.f;
  int airJumpsUsed_ = 0;
};

}  // namespace pp