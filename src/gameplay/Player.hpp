#pragma once
#include "audio/Sfx.hpp"
#include "combat/Hit.hpp"
#include "gameplay/Abilities.hpp"
#include "gameplay/FxCue.hpp"
#include "gameplay/PlayerConfig.hpp"
#include "gameplay/PlayerData.hpp"
#include "input/AttackInput.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Animator.hpp"
#include <SDL3/SDL.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace pp {

// A live sword hitbox this tick, plus what it delivers.
struct SwordStrike {
  StrikeArea area;
  Hit hit;
  Aim dir;
};

// What to draw for the slash effect.
struct SlashVisual {
  StrikeArea area;
  float progress;  // 0 at the start of the active window, 1 when fully faded
  int sweep = 1;   // which way the blade turns; alternates through the combo
  bool finisher = false;
};

// A throw the player decided to make this tick; LevelSession spawns the projectile.
struct BoomerangThrow {
  SDL_FPoint dir;  // normalized
  int facing;      // +1 right, -1 left
};

class Player {
public:
  // `data` must outlive the player.
  Player(PhysicsWorld& world, const PlayerData& data, SDL_FPoint feet);
  ~Player();
  Player(const Player&) = delete;
  Player& operator=(const Player&) = delete;

    // --- Boomerang ---
  std::optional<BoomerangThrow> takeThrow();  // consumed once by LevelSession
  void onBoomerangCaught();                   // clears "in flight", starts the cooldown
  void resetBoomerang();                      // forget any flight (respawn)
  bool boomerangInFlight() const { return boomerangBusy_; }

  // Tick order: update() -> PhysicsWorld::step() -> postStep().
  void update(const InputManager& input, float dt);
  void postStep();
  void teleportToFeet(SDL_FPoint feet);

  // Interpolated between the last two physics states (alpha in [0,1)).
  SDL_FPoint renderCenter(float alpha) const;
  SDL_FPoint spritePosition(float alpha) const;  // top-left of the sprite

  SDL_FRect bounds() const;  // collision AABB in pixels (current physics state)
  SDL_FPoint feet() const { return {pos_.x, pos_.y + halfHeight()}; }
  int frame() const { return animator_.frame(); }
  bool facingLeft() const { return facingLeft_; }
  bool grounded() const { return grounded_; }
  int airJumpsUsed() const { return airJumpsUsed_; }
  SDL_FPoint velocity() const { return vel_; }  // px/s, as of the last update()

  // Moving platforms: vertical speed of whatever the player stands on, and a nudge to ride it.
  void setGroundVelocityY(float vy) { groundVy_ = vy; }
  void carry(SDL_FPoint delta);

  // Sound cues raised since the last call (consumed by LevelSession).
  std::vector<Sfx> takeSfx() { return std::exchange(sfx_, {}); }

  // Headroom checks need the level: LevelSession supplies "does this rect hit something solid?".
  void setSolidQuery(std::function<bool(const SDL_FRect&)> query) { solidAt_ = std::move(query); }
  std::vector<FxCue> takeFx() { return std::exchange(fx_, {}); }
  // Visual squash-and-stretch scale (1,1 = neutral), anchored at the feet.
  SDL_FPoint squash() const { return {squashX_, squashY_}; }
  bool crouching() const { return crouching_; }
  bool wallSliding() const { return wallSliding_; }
  // Down-strike bounce. Returns false if this strike already bounced.
  bool pogo(std::uint32_t attackId);
  // --- Weapons ---
  WeaponInventory& weapons() { return weapons_; }
  WeaponSlot activeSlot() const { return weapons_.active(); }
  bool weaponAvailable(WeaponSlot slot) const { return weapons_.available(data_.weapons, slot, abilities_); }
  const WeaponDef* weapon(WeaponSlot slot) const { return weapons_.weapon(data_.weapons, slot); }
  // A newly found weapon goes straight into your hands (no-op if `abilityId` grants none).
  void selectWeaponFor(std::string_view abilityId);
  Abilities& abilities() { return abilities_; }
  const Abilities& abilities() const { return abilities_; }

  // --- Health ---
  int health() const { return health_; }
  int maxHealth() const { return maxHealth_; }
  bool dead() const { return dead_; }
  bool invulnerable() const { return invuln_ > 0.f; }
  // True on the "off" frames of the post-hit blink (skip drawing the sprite).
  bool blinkHidden() const {
    return !dead_ && invuln_ > 0.f && (static_cast<int>(invuln_ * 16.f) % 2 == 0);
  }
  // Applies damage and knockback away from the source (knockDir: -1 left, +1 right,
  // 0 none). Returns false if nothing happened (dead or invulnerable, unless
  // ignoreInvuln). Death is reported through dead().
  bool takeDamage(int amount, float knockDir, bool ignoreInvuln = false);
  // Full health, brief invulnerability, back at `feet`.
  void revive(SDL_FPoint feet);
  void restoreHealth() {
    if (!dead_) health_ = maxHealth_;
  }
  void setMaxHealth(int max) { maxHealth_ = max; health_ = max; }
  void addMaxHealth(int amount) { maxHealth_ += amount; health_ = maxHealth_; }  // also heals fully
  void setDamageBonus(int sword) { swordBonus_ = sword; }

  // --- Sword ---
  bool attacking() const { return attackStep_ >= 0; }
  int attackStep() const { return attackStep_; }  // -1 when not swinging
  // Present only while the hitbox is live (the active window of a swing).
  std::optional<SwordStrike> activeStrike() const;
  // Present from the start of the active window until the slash has faded.
  std::optional<SlashVisual> slashVisual(float alpha) const;

private:
  struct StateAnims {
    Animation idle, walk, sprint, jump, fall, hurt, death, throwing, crouch, wallSlide;
  };

  float halfHeight() const { return halfSegment_ + radius_; }  // current shape (changes when crouching)
  const SwordConfig& sword() const { return data_.sword; }
  const SwordStep& currentStep() const {
    return data_.sword.steps[static_cast<std::size_t>(attackStep_)];
  }
  bool touchingGround() const;
  int touchingWall() const;  // -1 wall on the left, +1 on the right, 0 none
  bool canStand() const;
  void setCrouching(bool crouch);
  
  void updateBoomerang(const InputManager& input, float dt, bool stunned);

  // Boomerang state
  bool boomerangBusy_ = false;  // thrown and not yet caught
  Aim throwAim_;                // arrow throw waiting out its two-press window
  float throwAimTime_ = 0.f;
  void startThrow();
  float throwCooldown_ = 0.f;
  float throwTimer_ = 0.f;      // > 0 while the throw pose plays
  std::optional<BoomerangThrow> pendingThrow_;

  void updateWeaponSwitch(const InputManager& input);
  void updateSword(const InputManager& input, float dt, float& vx);
  // `arrows` empty: an attack-ahead key press, aimed by facing and the move keys.
  void startAttack(int step, const InputManager& input, Aim arrows, float& vx);
  void aimAttack(Aim aim);
  // Arrow attacks may still be re-aimed until the hitbox goes live.
  bool aimOpen() const { return aimingWithArrows_ && attacking() && attackTime_ < currentStep().windup; }
  void cancelAttack();
  StrikeArea strikeAreaAt(SDL_FPoint center, const SwordStep& step) const;
  SDL_FPoint knockbackFor(const SwordStep& step) const;

  const PlayerData& data_;
  const PlayerConfig& cfg_;
  Abilities abilities_;
  WeaponInventory weapons_;
  StateAnims anim_;
  std::vector<Animation> swordAnims_;  // one per combo step, fps fitted to the step duration
  b2BodyId body_ = b2_nullBodyId;
  b2ShapeId shape_ = b2_nullShapeId;

  SDL_FPoint pos_{}, prev_{}, vel_{};  // body center, pixels
  Animator animator_;
  bool facingLeft_ = false;
  bool grounded_ = false;
  float groundVy_ = 0.f;
  std::vector<Sfx> sfx_;
  float airFallSpeed_ = 0.f;  // fastest downward speed this airtime; decides if a landing is audible
  bool jumping_ = false;  // true while a jump is rising (enables the early-release cut)
  float coyote_ = 0.f;
  float jumpBuffer_ = 0.f;
  int airJumpsUsed_ = 0;

  // Health
  int health_ = 0;
  int maxHealth_ = 5;
  int swordBonus_ = 0;
  bool dead_ = false;
  float invuln_ = 0.f;
  float hurtTimer_ = 0.f;  // > 0: knocked back, no control

  // Sword state. attackStep_ == -1 means not swinging.
  int attackStep_ = -1;
  float attackTime_ = 0.f;
  bool attackQueued_ = false;  // a press arrived mid-swing; chain when the step ends
  int nextComboStep_ = 0;      // step a press within comboTimer_ will start
  float comboTimer_ = 0.f;
  float swordCooldown_ = 0.f;
  Aim attackAim_{1, 0};
  bool aimingWithArrows_ = false;
  AttackInput attackInput_;
  Aim queuedAim_;           // arrows for the queued combo step (empty: an attack-ahead press)
  float queuedAge_ = 0.f;
  int attackFacing_ = 1;
  std::uint32_t attackId_ = 0;

  std::function<bool(const SDL_FRect&)> solidAt_;
  float radius_ = 0.f;  // current collision shape (standing or crouching)
  float halfSegment_ = 0.f;
  bool crouching_ = false;
  bool wallSliding_ = false;
  int lastWallDir_ = 1;
  float wallCoyote_ = 0.f;
  float wallLock_ = 0.f;
  float squashX_ = 1.f, squashY_ = 1.f;
  float dustTimer_ = 0.f, wallDustTimer_ = 0.f;
  std::uint32_t lastPogoAttack_ = 0;
  std::vector<FxCue> fx_;
};

}  // namespace pp