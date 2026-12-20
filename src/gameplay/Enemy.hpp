#pragma once
#include "combat/Hit.hpp"
#include "core/Camera.hpp"
#include "gameplay/EnemyDef.hpp"
#include "gameplay/Projectile.hpp"
#include "render/Renderer.hpp"
#include <cstdint>
#include <optional>

namespace pp {

class Level;

// A tile-grid-collision enemy driven by a small state machine; all tuning
// comes from its EnemyDef. Position is the bottom-center of its body box.
// Variants (flying, ranged, armored, shielded) are data, not subclasses.
class Enemy final : public Hurtable {
public:
  enum class State { Idle, Patrol, Detect, Chase, Attack, Hurt, Dead };

  // `def` must outlive the enemy.
  Enemy(const EnemyDef& def, SDL_FPoint feet);

  void update(float dt, const Level& level, const SDL_FRect& playerBounds);
  void render(Renderer& r, const Camera& cam) const;
  void reset();  // back to spawn, full health, idle

  SDL_FRect hurtbox() const override;
  bool takeHit(const Hit& hit) override;

  bool dead() const { return state_ == State::Dead; }
  State state() const { return state_; }
  bool dealsContactDamage() const { return state_ != State::Hurt && state_ != State::Dead; }
  int contactDamage() const;

  // A shot fired this tick (consumed once by LevelSession).
  std::optional<ProjectileSpawn> takeShot() {
    const auto s = shot_;
    shot_.reset();
    return s;
  }
  // Where a shield blocked a hit this tick (for sparks), consumed once.
  std::optional<SDL_FPoint> takeBlock() {
    const auto b = block_;
    block_.reset();
    return b;
  }

private:
  SDL_FRect bodyBox() const {
    return {x_ - def_->width * 0.5f, y_ - def_->height, def_->width, def_->height};
  }
  bool attackActive() const;
  bool engaged() const;
  void enterState(State s) {
    state_ = s;
    stateTime_ = 0.f;
  }
  void faceToward(float dx) {
    if (dx > 4.f) facing_ = 1;
    else if (dx < -4.f) facing_ = -1;
  }
  void fire(const SDL_FRect& playerBounds);
  bool ledgeAhead(const Level& level, int dir) const;
  bool moveX(const Level& level, float dx);  // true if it hit a wall
  void moveY(const Level& level, float dy);

  const EnemyDef* def_;
  SDL_FPoint home_;
  float x_ = 0.f, y_ = 0.f;  // bottom-center
  float vx_ = 0.f, vy_ = 0.f;
  int facing_ = 1;
  bool grounded_ = false;

  State state_ = State::Idle;
  float stateTime_ = 0.f;
  float time_ = 0.f;  // runs forever; drives the hover bob and wing flaps
  int health_ = 0;
  float attackCooldown_ = 0.f;
  float flash_ = 0.f;
  float blockFlash_ = 0.f;
  float barTimer_ = 0.f;
  bool shotFired_ = false;
  std::uint32_t lastAttackId_ = 0;
  std::optional<ProjectileSpawn> shot_;
  std::optional<SDL_FPoint> block_;
};

}  // namespace pp