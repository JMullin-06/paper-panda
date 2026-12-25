#include "gameplay/Player.hpp"
#include <algorithm>
#include <cmath>

namespace pp {

namespace {
constexpr float kPpm = PhysicsWorld::kPixelsPerMeter;
constexpr int kMaxContacts = 8;
constexpr float kMinGroundNormalY = 0.7f;   // steeper than ~45 deg is not "ground"
constexpr float kGroundSeparation = 0.02f;  // meters; ignore far-off speculative contacts
constexpr float kRisingEpsilon = 30.f;      // px/s; a rising body is never grounded
constexpr float kMinWallNormalX = 0.9f;     // a surface this vertical counts as a wall

float moveToward(float v, float target, float maxDelta) {
  if (v < target) return std::min(v + maxDelta, target);
  return std::max(v - maxDelta, target);
}

b2Vec2 toMeters(SDL_FPoint p) { return {p.x / kPpm, p.y / kPpm}; }
SDL_FPoint toPixels(b2Vec2 v) { return {v.x * kPpm, v.y * kPpm}; }
}  // namespace

Player::Player(PhysicsWorld& world, const PlayerData& data, SDL_FPoint feet)
    : data_(data), cfg_(data.movement) {
  radius_ = cfg_.bodyRadius;
  halfSegment_ = cfg_.bodyHalfSegment;

  // Resolve every animation up front so a bad data file fails at startup.
  const AnimationSet& set = data.animations;
  anim_ = StateAnims{set.require("idle"), set.require("walk"), set.require("sprint"),
                     set.require("jump"), set.require("fall"), set.require("hurt"),
                     set.require("death"), set.require("throw"),
                     set.require("crouch"), set.require("wall_slide")};
  // The throw animation spans exactly the throw pose time.
  anim_.throwing.loop = false;
  if (data.boomerang.throwAnimTime > 0.f) {
    anim_.throwing.fps =
        static_cast<float>(anim_.throwing.frameCount) / data.boomerang.throwAnimTime;
  }
  for (const SwordStep& step : data.sword.steps) {
    Animation a = set.require(step.animation);
    a.loop = false;
    a.fps = static_cast<float>(a.frameCount) / step.duration();  // animation spans the whole swing
    swordAnims_.push_back(a);
  }
  maxHealth_ = cfg_.maxHealth;
  health_ = maxHealth_;

  const SDL_FPoint center{feet.x, feet.y - halfHeight()};

  b2BodyDef bd = b2DefaultBodyDef();
  bd.type = b2_dynamicBody;
  bd.position = toMeters(center);
  bd.fixedRotation = true;
  bd.enableSleep = false;  // we drive velocity every tick; never let it nap
  body_ = b2CreateBody(world.id(), &bd);

  b2ShapeDef sd = makeShapeDef(0.f);  // zero friction: the controller owns horizontal motion
  sd.density = 1.f;
  const b2Capsule capsule{{0.f, -cfg_.bodyHalfSegment / kPpm},
                          {0.f, cfg_.bodyHalfSegment / kPpm},
                          cfg_.bodyRadius / kPpm};
  shape_ = b2CreateCapsuleShape(body_, &sd, &capsule);

  pos_ = prev_ = center;
}

Player::~Player() {
  if (b2Body_IsValid(body_)) b2DestroyBody(body_);
}

bool Player::touchingGround() const {
  b2ContactData contacts[kMaxContacts];
  const int n = b2Body_GetContactData(body_, contacts, kMaxContacts);
  for (int i = 0; i < n; ++i) {
    const b2ContactData& c = contacts[i];
    // The manifold normal points from shape A to shape B. Flip it so it always
    // points from the player toward the other shape (down = +y).
    const bool playerIsA = B2_ID_EQUALS(c.shapeIdA, shape_);
    const float ny = playerIsA ? c.manifold.normal.y : -c.manifold.normal.y;
    if (ny < kMinGroundNormalY) continue;
    for (int p = 0; p < c.manifold.pointCount; ++p) {
      if (c.manifold.points[p].separation < kGroundSeparation) return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------------------
// Health
// ---------------------------------------------------------------------------

void Player::updateWeaponSwitch(const InputManager& in) {
  static constexpr Action kActions[kWeaponSlots] = {Action::WeaponMelee, Action::WeaponRanged, Action::WeaponMagic};
  weapons_.settle(data_.weapons, abilities_);
  for (std::size_t i = 0; i < kWeaponSlots; ++i) {
    if (in.pressed(kActions[i]) && weapons_.select(data_.weapons, static_cast<WeaponSlot>(i), abilities_)) {
      sfx_.push_back(Sfx::MenuMove);
    }
  }
}

void Player::selectWeaponFor(std::string_view abilityId) {
  for (std::size_t i = 0; i < kWeaponSlots; ++i) {
    const auto slot = static_cast<WeaponSlot>(i);
    if (const WeaponDef* w = weapon(slot); w && w->ability == abilityId) weapons_.select(data_.weapons, slot, abilities_);
  }
}

bool Player::takeDamage(int amount, float knockDir, bool ignoreInvuln) {
  if (dead_ || amount <= 0 || (invuln_ > 0.f && !ignoreInvuln)) return false;
  health_ = std::max(0, health_ - amount);
  cancelAttack();
  jumping_ = false;
  jumpBuffer_ = 0.f;

  const float kx = knockDir * cfg_.hurtKnockbackX;
  const float ky = knockDir == 0.f ? 0.f : cfg_.hurtKnockbackY;
  b2Body_SetLinearVelocity(body_, {kx / kPpm, ky / kPpm});
  vel_ = {kx, ky};

  if (health_ == 0) {
    dead_ = true;
    hurtTimer_ = 0.f;
  } else {
    invuln_ = cfg_.invulnTime;
    hurtTimer_ = cfg_.hurtStunTime;
  }
  sfx_.push_back(dead_ ? Sfx::Death : Sfx::Hurt);
  return true;
}

void Player::revive(SDL_FPoint feet) {
  teleportToFeet(feet);
  health_ = maxHealth_;
  dead_ = false;
  hurtTimer_ = 0.f;
  invuln_ = cfg_.respawnInvulnTime;
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------

void Player::update(const InputManager& in, float dt) {
  const b2Vec2 v = b2Body_GetLinearVelocity(body_);
  float vx = v.x * kPpm;
  float vy = v.y * kPpm;

  attackInput_.update(in);

  // Switching only changes which slot is active: swings, throws and movement carry on.
  updateWeaponSwitch(in);

  // --- State and timers ----------------------------------------------------
  invuln_ = std::max(0.f, invuln_ - dt);
  const bool stunned = dead_ || hurtTimer_ > 0.f;  // no control this tick
  hurtTimer_ = std::max(0.f, hurtTimer_ - dt);
  wallLock_ = std::max(0.f, wallLock_ - dt);

  const bool wasGrounded = grounded_;
  grounded_ = (vy - groundVy_) > -kRisingEpsilon && touchingGround();
  if (!grounded_) {
    airFallSpeed_ = std::max(airFallSpeed_, vy);
  } else {
    if (!wasGrounded && airFallSpeed_ > 160.f && !dead_) {
      sfx_.push_back(Sfx::Land);
      const float amount = std::clamp((airFallSpeed_ - 160.f) / 500.f, 0.15f, 1.f);
      squashX_ = 1.f + 0.30f * amount;  // harder landings squash more
      squashY_ = 1.f - 0.30f * amount;
      fx_.push_back(FxCue{FxCue::Type::Land, {pos_.x, pos_.y + halfHeight()}, 0.f, amount});
    }
    airFallSpeed_ = 0.f;
  }

  // --- Crouch: S on the ground; standing back up needs headroom -------------
  if (!stunned && grounded_ && in.down(Action::MoveDown)) {
    setCrouching(true);
  } else if (crouching_ && canStand()) {
    setCrouching(false);
  }

  // --- Wall contact ----------------------------------------------------------
  // Wall slide and wall jump come with the Jump Boots (the "doubleJump" ability).
  const bool wallMoves = cfg_.wallMovement && abilities_.doubleJump;
  const int wallDir = (wallMoves && !grounded_ && !stunned) ? touchingWall() : 0;
  if (wallDir != 0) {
    wallCoyote_ = cfg_.wallCoyoteTime;
    lastWallDir_ = wallDir;
  } else {
    wallCoyote_ = std::max(0.f, wallCoyote_ - dt);
  }
  if (grounded_) wallCoyote_ = 0.f;
  // Sliding needs you to be falling and pushing toward the wall.
  wallSliding_ = wallDir != 0 && vy > 0.f && in.axisX() == static_cast<float>(wallDir);

  // --- Jump timers ------------------------------------------------------------
  if (!stunned && in.pressed(Action::Jump)) {
    jumpBuffer_ = cfg_.jumpBufferTime;
  } else {
    jumpBuffer_ = std::max(0.f, jumpBuffer_ - dt);
  }

  if (grounded_) {
    coyote_ = cfg_.coyoteTime;
    airJumpsUsed_ = 0;
    jumping_ = false;
  } else {
    coyote_ = std::max(0.f, coyote_ - dt);
  }

  // --- Jumping ------------------------------------------------------------------
  const bool canGroundJump = jumpBuffer_ > 0.f && coyote_ > 0.f && (!crouching_ || canStand());
  if (!stunned && canGroundJump) {
    // Ground jump (or within coyote time after leaving a ledge). Consumes both
    // timers so one press can never produce two jumps.
    if (crouching_) setCrouching(false);
    vy = -cfg_.jumpSpeed;
    jumpBuffer_ = 0.f;
    coyote_ = 0.f;
    jumping_ = true;
    sfx_.push_back(Sfx::Jump);
    squashX_ = 0.80f;  // stretch
    squashY_ = 1.25f;
    fx_.push_back(FxCue{FxCue::Type::Jump, {pos_.x, pos_.y + halfHeight()}, 0.f, 1.f});
  } else if (!stunned && in.pressed(Action::Jump) && !grounded_ && wallCoyote_ > 0.f) {
    // Wall jump: kicks away from the wall and briefly takes over horizontal control.
    vy = -cfg_.wallJumpSpeedY;
    vx = -static_cast<float>(lastWallDir_) * cfg_.wallJumpSpeedX;
    wallLock_ = cfg_.wallJumpLock;
    wallCoyote_ = 0.f;
    jumpBuffer_ = 0.f;
    jumping_ = true;
    facingLeft_ = lastWallDir_ > 0;  // face away from the wall
    sfx_.push_back(Sfx::Jump);
    squashX_ = 0.80f;
    squashY_ = 1.25f;
    fx_.push_back(FxCue{FxCue::Type::WallJump,
                        {pos_.x + static_cast<float>(lastWallDir_) * radius_, pos_.y},
                        static_cast<float>(-lastWallDir_), 1.f});
  } else if (!stunned && in.pressed(Action::Jump) && abilities_.doubleJump &&
             airJumpsUsed_ < cfg_.maxAirJumps) {
    // Air jump: needs a FRESH press (never a buffered one), so a landing
    // buffer can't be burned as a double jump.
    vy = -cfg_.doubleJumpSpeed;
    ++airJumpsUsed_;
    jumpBuffer_ = 0.f;
    jumping_ = true;
    sfx_.push_back(Sfx::DoubleJump);
    squashX_ = 0.82f;
    squashY_ = 1.22f;
  }

  // Variable height: letting go while rising clamps upward speed.
  if (jumping_) {
    if (vy >= 0.f) {
      jumping_ = false;
    } else if (!in.down(Action::Jump) && vy < -cfg_.jumpCutSpeed) {
      vy = -cfg_.jumpCutSpeed;
    }
  }

  // --- Sword and boomerang (may start a swing and kick vx for a lunge) ----------
  if (!stunned) updateSword(in, dt, vx);
  updateBoomerang(in, dt, stunned);
  const bool swinging = attacking();

  // --- Horizontal movement --------------------------------------------------------
  const float axis = stunned ? 0.f : in.axisX();
  float maxSpeed = crouching_ ? cfg_.runSpeed * cfg_.crouchSpeedScale
                              : (in.down(Action::Sprint) ? cfg_.sprintSpeed : cfg_.runSpeed);
  float rate;
  if (stunned) {
    rate = cfg_.stunDecel;  // let the knockback bleed off
  } else if (swinging && grounded_) {
    // Committed to the swing: slow top speed, gentle deceleration so the lunge carries.
    maxSpeed *= sword().groundMoveScale;
    rate = sword().attackDecel;
  } else if (axis == 0.f || vx * axis < 0.f) {
    rate = grounded_ ? cfg_.groundDecel : cfg_.airDecel;  // stopping or turning around
  } else {
    rate = grounded_ ? cfg_.groundAccel : cfg_.airAccel;
  }
  if (stunned || wallLock_ <= 0.f) {  // a wall jump owns the horizontal speed for a moment
    vx = moveToward(vx, axis * maxSpeed, rate * dt);
  }

  // --- Gravity shaping and write-back ----------------------------------------------
  vy = std::min(vy, cfg_.maxFallSpeed);
  if (wallSliding_) vy = std::min(vy, cfg_.wallSlideSpeed);
  b2Body_SetGravityScale(body_, vy > 0.f ? cfg_.fallGravityScale : 1.f);
  b2Body_SetLinearVelocity(body_, {vx / kPpm, vy / kPpm});
  vel_ = {vx, vy};

  // --- Facing and animation -----------------------------------------------------------
  if (!swinging && axis != 0.f) facingLeft_ = axis < 0.f;

  if (dead_) {
    animator_.play(anim_.death);
  } else if (stunned) {
    animator_.play(anim_.hurt);
  } else if (!swinging) {  // while swinging, the attack animation is already playing
    if (throwTimer_ > 0.f) {
      animator_.play(anim_.throwing);
    } else if (wallSliding_) {
      animator_.play(anim_.wallSlide);
    } else if (!grounded_) {
      animator_.play(vy < 0.f ? anim_.jump : anim_.fall);
    } else if (crouching_) {
      animator_.play(anim_.crouch);
    } else if (std::fabs(vx) > 5.f) {
      animator_.play(std::fabs(vx) > cfg_.runSpeed + 10.f ? anim_.sprint : anim_.walk);
    } else {
      animator_.play(anim_.idle);
    }
  }
  animator_.update(dt);

  // --- Squash and stretch (visual only): a spring back to neutral or the crouch shape ----
  const float targetX = crouching_ ? 1.10f : 1.f;
  const float targetY = crouching_ ? 0.75f : 1.f;
  const float k = 1.f - std::exp(-16.f * dt);
  squashX_ += (targetX - squashX_) * k;
  squashY_ += (targetY - squashY_) * k;

  // --- Dust -------------------------------------------------------------------------------
  const float feetY = pos_.y + halfHeight();
  if (wallSliding_) {
    wallDustTimer_ -= dt;
    if (wallDustTimer_ <= 0.f) {
      wallDustTimer_ = 0.09f;
      fx_.push_back(FxCue{FxCue::Type::WallSlide,
                          {pos_.x + static_cast<float>(lastWallDir_) * radius_, feetY - 8.f}, 0.f, 1.f});
    }
  }
  if (grounded_ && !crouching_ && std::fabs(vx) > 110.f) {
    dustTimer_ -= dt;
    if (dustTimer_ <= 0.f) {
      dustTimer_ = 0.16f;
      fx_.push_back(FxCue{FxCue::Type::Run, {pos_.x, feetY}, vx > 0.f ? -1.f : 1.f, 1.f});
    }
  } else {
    dustTimer_ = 0.05f;
  }
}

void Player::updateSword(const InputManager& in, float dt, float& vx) {
  const SwordConfig& cfg = sword();

  swordCooldown_ = std::max(0.f, swordCooldown_ - dt);
  if (comboTimer_ > 0.f) {
    comboTimer_ -= dt;
    if (comboTimer_ <= 0.f) {
      comboTimer_ = 0.f;
      nextComboStep_ = 0;
    }
  }
  if (!abilities_.sword || cfg.steps.empty()) return;

  const int lastStep = static_cast<int>(cfg.steps.size()) - 1;

  // Arrows swing only while the melee slot is in hand; a bound SwordAttack key always swings.
  const bool arrowPressed = attackInput_.pressed().any() && activeSlot() == WeaponSlot::Melee;
  const bool ahead = in.pressed(Action::SwordAttack);
  const Aim arrows = arrowPressed ? attackInput_.aim() : Aim{};
  constexpr float kChordTime = 0.06f;  // presses this close together are one diagonal
  queuedAge_ += dt;

  if (arrowPressed && aimOpen()) {
    Aim aim = attackAim_;
    aim.merge(attackInput_.pressed());
    aimAttack(aim);
  } else if (ahead || arrowPressed) {
    if (attacking()) {
      if (attackStep_ < lastStep) {  // chain when this step ends
        if (arrowPressed && attackQueued_ && queuedAim_.any() && queuedAge_ <= kChordTime) {
          queuedAim_.merge(attackInput_.pressed());
        } else {
          queuedAim_ = arrows;
        }
        attackQueued_ = true;
        queuedAge_ = 0.f;
      }
    } else if (comboTimer_ > 0.f) {
      startAttack(nextComboStep_, in, arrows, vx);  // inside the combo window
    } else if (swordCooldown_ <= 0.f) {
      startAttack(0, in, arrows, vx);
    }
  }
  if (!attacking()) return;

  const bool wasOpen = aimOpen();
  attackTime_ += dt;
  // The arrow aim locks as the hitbox goes live, and only then can a forward strike lunge.
  if (wasOpen && !aimOpen() && grounded_ && attackAim_.y == 0 && currentStep().lunge > 0.f) {
    vx = static_cast<float>(attackFacing_) * currentStep().lunge;
  }
  if (attackTime_ < currentStep().duration()) return;

  // The step is over: chain into the next one, or wind down.
  const int finished = attackStep_;
  if (attackQueued_ && finished < lastStep) {
    startAttack(finished + 1, in, queuedAim_, vx);
    return;
  }
  attackStep_ = -1;
  attackTime_ = 0.f;
  attackQueued_ = false;
  if (finished < lastStep) {
    nextComboStep_ = finished + 1;
    comboTimer_ = cfg.comboWindow;
  } else {
    nextComboStep_ = 0;
    comboTimer_ = 0.f;
    swordCooldown_ = cfg.cooldown;
  }
}

void Player::startAttack(int step, const InputManager& in, Aim arrows, float& vx) {
  const SwordStep& s = sword().steps[static_cast<std::size_t>(step)];
  sfx_.push_back(Sfx::SwordSwing);  // plays on every combo step
  attackStep_ = step;
  attackTime_ = 0.f;
  attackQueued_ = false;
  nextComboStep_ = 0;
  comboTimer_ = 0.f;
  ++attackId_;

  // Swing toward a held direction; facing is then locked for the whole swing.
  const float axisX = in.axisX();
  if (axisX != 0.f) facingLeft_ = axisX < 0.f;

  aimingWithArrows_ = arrows.any();
  if (aimingWithArrows_) {
    aimAttack(arrows);
  } else {
    const float axisY = in.axisY();  // +1 = S held, -1 = W held
    const int facing = facingLeft_ ? -1 : 1;
    if (!grounded_ && axisY > 0.f) {
      aimAttack({0, 1});
    } else if (axisY < 0.f) {
      aimAttack({0, -1});
    } else {
      aimAttack({facing, 0});
    }
    if (grounded_ && attackAim_.y == 0 && s.lunge > 0.f) vx = static_cast<float>(attackFacing_) * s.lunge;
  }
  animator_.playFromStart(swordAnims_[static_cast<std::size_t>(step)]);
}

void Player::aimAttack(Aim aim) {
  attackAim_ = aim;
  if (aim.x != 0) facingLeft_ = aim.x < 0;
  attackFacing_ = facingLeft_ ? -1 : 1;
}

void Player::cancelAttack() {
  attackStep_ = -1;
  attackTime_ = 0.f;
  attackQueued_ = false;
  nextComboStep_ = 0;
  comboTimer_ = 0.f;
}

StrikeArea Player::strikeAreaAt(SDL_FPoint center, const SwordStep& s) const {
  // Every direction reaches as far from the body's center. Standing sizes: crouching keeps the reach.
  const float tip = cfg_.bodyHalfSegment + cfg_.bodyRadius + s.reach;
  return {center, attackAim_.direction(), cfg_.bodyRadius, tip, s.arc * 0.5f};
}

SDL_FPoint Player::knockbackFor(const SwordStep& s) const {
  if (attackAim_.y == 0) return {s.knockback.x * static_cast<float>(attackFacing_), s.knockback.y};
  const SDL_FPoint d = attackAim_.direction();
  return {d.x * std::fabs(s.knockback.x), d.y * std::fabs(s.knockback.x)};
}

std::optional<SwordStrike> Player::activeStrike() const {
  if (!attacking()) return std::nullopt;
  const SwordStep& s = currentStep();
  if (attackTime_ < s.windup || attackTime_ >= s.windup + s.active) return std::nullopt;
  return SwordStrike{strikeAreaAt(pos_, s), Hit{s.damage + swordBonus_, knockbackFor(s), attackId_}, attackAim_};
}

std::optional<SlashVisual> Player::slashVisual(float alpha) const {
  if (!attacking()) return std::nullopt;
  const SwordStep& s = currentStep();
  if (attackTime_ < s.windup) return std::nullopt;
  const float progress = (attackTime_ - s.windup) / (s.active + sword().slashFade);
  if (progress >= 1.f) return std::nullopt;
  const int sweep = (attackStep_ % 2 == 0 ? 1 : -1) * attackFacing_;
  const bool finisher = attackStep_ + 1 == static_cast<int>(sword().steps.size());
  return SlashVisual{strikeAreaAt(renderCenter(alpha), s), progress, sweep, finisher};
}

// ---------------------------------------------------------------------------

int Player::touchingWall() const {
  b2ContactData contacts[kMaxContacts];
  const int n = b2Body_GetContactData(body_, contacts, kMaxContacts);
  for (int i = 0; i < n; ++i) {
    const b2ContactData& c = contacts[i];
    // The manifold normal points from shape A to shape B; flip it so it points from the
    // player toward the other shape.
    const bool playerIsA = B2_ID_EQUALS(c.shapeIdA, shape_);
    const float nx = playerIsA ? c.manifold.normal.x : -c.manifold.normal.x;
    if (std::fabs(nx) < kMinWallNormalX) continue;
    for (int p = 0; p < c.manifold.pointCount; ++p) {
      if (c.manifold.points[p].separation < kGroundSeparation) return nx > 0.f ? 1 : -1;
    }
  }
  return 0;
}

bool Player::canStand() const {
  if (!crouching_ || !solidAt_) return true;
  const float standHeight = 2.f * (cfg_.bodyHalfSegment + cfg_.bodyRadius);
  const float feetY = pos_.y + halfHeight();
  // Slightly shrunk so brushing a wall or the floor doesn't count as blocked.
  const SDL_FRect box{pos_.x - cfg_.bodyRadius + 1.f, feetY - standHeight,
                      2.f * cfg_.bodyRadius - 2.f, standHeight - 1.5f};
  return !solidAt_(box);
}

void Player::setCrouching(bool crouch) {
  if (crouch == crouching_) return;
  const float newRadius = crouch ? cfg_.crouchRadius : cfg_.bodyRadius;
  const float newHalfSegment = crouch ? cfg_.crouchHalfSegment : cfg_.bodyHalfSegment;
  const float feetY = pos_.y + halfHeight();  // the feet stay where they are
  const float newCenterY = feetY - (newHalfSegment + newRadius);

  b2DestroyShape(shape_, true);
  b2ShapeDef sd = makeShapeDef(0.f);
  sd.density = 1.f;
  const b2Capsule capsule{{0.f, -newHalfSegment / kPpm}, {0.f, newHalfSegment / kPpm},
                          newRadius / kPpm};
  shape_ = b2CreateCapsuleShape(body_, &sd, &capsule);

  // Move both the current and the previous position so rendering doesn't glide.
  const float dy = newCenterY - pos_.y;
  pos_.y += dy;
  prev_.y += dy;
  b2Body_SetTransform(body_, toMeters(pos_), b2MakeRot(0.f));

  radius_ = newRadius;
  halfSegment_ = newHalfSegment;
  crouching_ = crouch;
}

bool Player::pogo(std::uint32_t attackId) {
  if (dead_ || attackId == lastPogoAttack_) return false;  // one bounce per strike
  lastPogoAttack_ = attackId;
  const b2Vec2 v = b2Body_GetLinearVelocity(body_);
  b2Body_SetLinearVelocity(body_, {v.x, -cfg_.pogoSpeed / kPpm});
  jumping_ = false;       // no early-release cut on a bounce
  airJumpsUsed_ = 0;      // a bounce refreshes the air jump
  coyote_ = 0.f;
  squashX_ = 0.85f;
  squashY_ = 1.2f;
  fx_.push_back(FxCue{FxCue::Type::Pogo, feet(), 0.f, 1.f});
  return true;
}

void Player::postStep() {
  prev_ = pos_;
  pos_ = toPixels(b2Body_GetPosition(body_));
}

void Player::carry(SDL_FPoint d) {
  pos_.x += d.x;  // prev_ is left alone, so rendering interpolates the carried motion
  pos_.y += d.y;
  b2Body_SetTransform(body_, toMeters(pos_), b2MakeRot(0.f));
}

void Player::teleportToFeet(SDL_FPoint feet) {
  const SDL_FPoint center{feet.x, feet.y - halfHeight()};
  b2Body_SetTransform(body_, toMeters(center), b2MakeRot(0.f));
  b2Body_SetLinearVelocity(body_, {0.f, 0.f});
  airFallSpeed_ = 0.f;
  wallSliding_ = false;
  wallCoyote_ = wallLock_ = 0.f;
  pos_ = prev_ = center;
  vel_ = {0.f, 0.f};
  jumping_ = false;
  coyote_ = jumpBuffer_ = 0.f;
  airJumpsUsed_ = 0;
  cancelAttack();
  swordCooldown_ = 0.f;
}

SDL_FRect Player::bounds() const {
  return {pos_.x - radius_, pos_.y - halfHeight(), radius_ * 2.f, halfHeight() * 2.f};
}

SDL_FPoint Player::renderCenter(float alpha) const {
  return {prev_.x + (pos_.x - prev_.x) * alpha, prev_.y + (pos_.y - prev_.y) * alpha};
}

SDL_FPoint Player::spritePosition(float alpha) const {
  // Align the sprite's bottom edge with the bottom of the collision capsule.
  const SDL_FPoint c = renderCenter(alpha);
  const float w = static_cast<float>(data_.animations.frameWidth());
  const float h = static_cast<float>(data_.animations.frameHeight());
  return {c.x - w * 0.5f, c.y + halfHeight() - h};
}

// ---------------------------------------------------------------------------
// Boomerang
// ---------------------------------------------------------------------------

void Player::updateBoomerang(const InputManager& in, float dt, bool stunned) {
  throwCooldown_ = std::max(0.f, throwCooldown_ - dt);
  throwTimer_ = std::max(0.f, throwTimer_ - dt);

  // An arrow throw leaves after a moment, so two presses a few ticks apart make a diagonal.
  constexpr float kChordTime = 0.05f;
  if (throwAim_.any()) {
    if (stunned) {  // hit before it left your hand
      throwAim_ = {};
      boomerangBusy_ = false;
      return;
    }
    throwAim_.merge(attackInput_.pressed());
    throwAimTime_ -= dt;
    if (throwAimTime_ > 0.f) return;
    const SDL_FPoint dir = throwAim_.direction();
    if (throwAim_.x != 0) facingLeft_ = throwAim_.x < 0;
    pendingThrow_ = BoomerangThrow{dir, facingLeft_ ? -1 : 1};
    throwAim_ = {};
    return;
  }

  if (stunned || !abilities_.boomerang) return;
  const bool arrows = attackInput_.pressed().any() && activeSlot() == WeaponSlot::Ranged;
  const bool ahead = in.pressed(Action::BoomerangThrow);
  if (!arrows && !ahead) return;
  if (boomerangBusy_ || throwCooldown_ > 0.f || attacking()) return;

  if (arrows) {
    throwAim_ = attackInput_.aim();
    throwAimTime_ = kChordTime;
  } else {
    // Throw-ahead key: toward a held direction, otherwise the way we face. W / S tilt it ~30 degrees.
    const float axisX = in.axisX();
    if (axisX != 0.f) facingLeft_ = axisX < 0.f;
    const int facing = facingLeft_ ? -1 : 1;
    const float axisY = in.axisY();  // -1 = W held, +1 = S held
    const float dy = axisY < 0.f ? -0.6f : (axisY > 0.f ? 0.6f : 0.f);
    const float len = std::sqrt(1.f + dy * dy);
    pendingThrow_ = BoomerangThrow{{static_cast<float>(facing) / len, dy / len}, facing};
  }
  startThrow();
}

void Player::startThrow() {
  boomerangBusy_ = true;
  sfx_.push_back(Sfx::Throw);
  throwTimer_ = data_.boomerang.throwAnimTime;
  if (throwTimer_ > 0.f) animator_.playFromStart(anim_.throwing);
}

std::optional<BoomerangThrow> Player::takeThrow() {
  const auto t = pendingThrow_;
  pendingThrow_.reset();
  return t;
}

void Player::onBoomerangCaught() {
  boomerangBusy_ = false;
  throwCooldown_ = data_.boomerang.cooldown;
}

void Player::resetBoomerang() {
  boomerangBusy_ = false;
  throwCooldown_ = 0.f;
  throwTimer_ = 0.f;
  pendingThrow_.reset();
  throwAim_ = {};
}

}  // namespace pp