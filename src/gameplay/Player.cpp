#include "gameplay/Player.hpp"

#include <algorithm>
#include <cmath>

namespace pp {

namespace {
constexpr float kPpm = PhysicsWorld::kPixelsPerMeter;
constexpr int kMaxContacts = 8;
constexpr float kMinGroundNormalY = 0.7f;  // steeper than ~45 deg is not "ground"
constexpr float kGroundSeparation = 0.02f; // meters; ignore far-off speculative contacts
constexpr float kRisingEpsilon = 30.f;     // px/s; a rising body is never grounded

float moveToward(float v, float target, float maxDelta) {
    if (v < target)
        return std::min(v + maxDelta, target);
    return std::max(v - maxDelta, target);
}

b2Vec2 toMeters(SDL_FPoint p) {
    return {p.x / kPpm, p.y / kPpm};
}
SDL_FPoint toPixels(b2Vec2 v) {
    return {v.x * kPpm, v.y * kPpm};
}
} // namespace

Player::Player(PhysicsWorld& world, const PlayerData& data, SDL_FPoint feet)
    : data_(data), cfg_(data.movement) {
    // Resolve every animation up front so a bad data file fails at startup.
    const AnimationSet& set = data.animations;
    anim_ = StateAnims{set.require("idle"),  set.require("walk"), set.require("sprint"),
                       set.require("jump"),  set.require("fall"), set.require("hurt"),
                       set.require("death"), set.require("throw")};
    // The throw animation spans exactly the throw pose time.
    anim_.throwing.loop = false;
    if (data.boomerang.throwAnimTime > 0.f) {
        anim_.throwing.fps =
            static_cast<float>(anim_.throwing.frameCount) / data.boomerang.throwAnimTime;
    }
    for (const SwordStep& step : data.sword.steps) {
        Animation a = set.require(step.animation);
        a.loop = false;
        a.fps =
            static_cast<float>(a.frameCount) / step.duration(); // animation spans the whole swing
        swordAnims_.push_back(a);
    }
    health_ = cfg_.maxHealth;

    const SDL_FPoint center{feet.x, feet.y - halfHeight()};

    b2BodyDef bd = b2DefaultBodyDef();
    bd.type = b2_dynamicBody;
    bd.position = toMeters(center);
    bd.fixedRotation = true;
    bd.enableSleep = false; // we drive velocity every tick; never let it nap
    body_ = b2CreateBody(world.id(), &bd);

    b2ShapeDef sd = makeShapeDef(0.f); // zero friction: the controller owns horizontal motion
    sd.density = 1.f;
    const b2Capsule capsule{{0.f, -cfg_.bodyHalfSegment / kPpm},
                            {0.f, cfg_.bodyHalfSegment / kPpm},
                            cfg_.bodyRadius / kPpm};
    shape_ = b2CreateCapsuleShape(body_, &sd, &capsule);

    pos_ = prev_ = center;
}

Player::~Player() {
    if (b2Body_IsValid(body_))
        b2DestroyBody(body_);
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
        if (ny < kMinGroundNormalY)
            continue;
        for (int p = 0; p < c.manifold.pointCount; ++p) {
            if (c.manifold.points[p].separation < kGroundSeparation)
                return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Health
// ---------------------------------------------------------------------------

bool Player::takeDamage(int amount, float knockDir, bool ignoreInvuln) {
    if (dead_ || amount <= 0 || (invuln_ > 0.f && !ignoreInvuln))
        return false;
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
    return true;
}

void Player::revive(SDL_FPoint feet) {
    teleportToFeet(feet);
    health_ = cfg_.maxHealth;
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

    // --- State and timers ----------------------------------------------------
    invuln_ = std::max(0.f, invuln_ - dt);
    const bool stunned = dead_ || hurtTimer_ > 0.f; // no control this tick
    hurtTimer_ = std::max(0.f, hurtTimer_ - dt);

    grounded_ = vy > -kRisingEpsilon && touchingGround();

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

    // --- Jumping -------------------------------------------------------------
    if (!stunned && jumpBuffer_ > 0.f && coyote_ > 0.f) {
        // Ground jump (or within coyote time after leaving a ledge). Consumes both
        // timers so one press can never produce two jumps.
        vy = -cfg_.jumpSpeed;
        jumpBuffer_ = 0.f;
        coyote_ = 0.f;
        jumping_ = true;
    } else if (!stunned && in.pressed(Action::Jump) && abilities_.doubleJump &&
               airJumpsUsed_ < cfg_.maxAirJumps) {
        // Air jump: needs a FRESH press (never a buffered one), so a landing
        // buffer can't be burned as a double jump.
        vy = -cfg_.doubleJumpSpeed;
        ++airJumpsUsed_;
        jumpBuffer_ = 0.f;
        jumping_ = true;
    }

    // Variable height: letting go while rising clamps upward speed.
    if (jumping_) {
        if (vy >= 0.f) {
            jumping_ = false;
        } else if (!in.down(Action::Jump) && vy < -cfg_.jumpCutSpeed) {
            vy = -cfg_.jumpCutSpeed;
        }
    }

    // --- Sword (may start a swing and kick vx for a lunge) -------------------
    if (!stunned)
        updateSword(in, dt, vx);
    const bool swinging = attacking();

    updateBoomerang(in, dt, stunned);
    // --- Horizontal movement -------------------------------------------------
    const float axis = stunned ? 0.f : in.axisX();
    float maxSpeed = in.down(Action::Sprint) ? cfg_.sprintSpeed : cfg_.runSpeed;
    float rate;
    if (stunned) {
        rate = cfg_.stunDecel; // let the knockback bleed off
    } else if (swinging && grounded_) {
        // Committed to the swing: slow top speed, gentle deceleration so the lunge carries.
        maxSpeed *= sword().groundMoveScale;
        rate = sword().attackDecel;
    } else if (axis == 0.f || vx * axis < 0.f) {
        rate = grounded_ ? cfg_.groundDecel : cfg_.airDecel; // stopping or turning around
    } else {
        rate = grounded_ ? cfg_.groundAccel : cfg_.airAccel;
    }
    vx = moveToward(vx, axis * maxSpeed, rate * dt);

    // --- Gravity shaping and write-back --------------------------------------
    vy = std::min(vy, cfg_.maxFallSpeed);
    b2Body_SetGravityScale(body_, vy > 0.f ? cfg_.fallGravityScale : 1.f);
    b2Body_SetLinearVelocity(body_, {vx / kPpm, vy / kPpm});
    vel_ = {vx, vy};

    // --- Facing and animation ------------------------------------------------
    if (!swinging && axis != 0.f)
        facingLeft_ = axis < 0.f;

    if (dead_) {
        animator_.play(anim_.death);
    } else if (stunned) {
        animator_.play(anim_.hurt);
    } else if (!swinging) { // while swinging, the attack animation is already playing
        if (throwTimer_ > 0.f) {
            animator_.play(anim_.throwing);
        } else if (!grounded_) {
            animator_.play(vy < 0.f ? anim_.jump : anim_.fall);
        } else if (std::fabs(vx) > 5.f) {
            animator_.play(std::fabs(vx) > cfg_.runSpeed + 10.f ? anim_.sprint : anim_.walk);
        } else {
            animator_.play(anim_.idle);
        }
    }
    animator_.update(dt);
}

// ---------------------------------------------------------------------------
// Sword
// ---------------------------------------------------------------------------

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
    if (!abilities_.sword || cfg.steps.empty())
        return;

    const int lastStep = static_cast<int>(cfg.steps.size()) - 1;

    if (in.pressed(Action::SwordAttack)) {
        if (attacking()) {
            if (attackStep_ < lastStep)
                attackQueued_ = true; // chain when this step ends
        } else if (comboTimer_ > 0.f) {
            startAttack(nextComboStep_, in, vx); // click inside the combo window
        } else if (swordCooldown_ <= 0.f) {
            startAttack(0, in, vx);
        }
    }
    if (!attacking())
        return;

    attackTime_ += dt;
    if (attackTime_ < currentStep().duration())
        return;

    // The step is over: chain into the next one, or wind down.
    const int finished = attackStep_;
    if (attackQueued_ && finished < lastStep) {
        startAttack(finished + 1, in, vx);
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

void Player::startAttack(int step, const InputManager& in, float& vx) {
    const SwordStep& s = sword().steps[static_cast<std::size_t>(step)];
    attackStep_ = step;
    attackTime_ = 0.f;
    attackQueued_ = false;
    nextComboStep_ = 0;
    comboTimer_ = 0.f;
    ++attackId_;

    // Swing toward a held direction; facing is then locked for the whole swing.
    const float axisX = in.axisX();
    if (axisX != 0.f)
        facingLeft_ = axisX < 0.f;
    attackFacing_ = facingLeft_ ? -1 : 1;

    const float axisY = in.axisY(); // +1 = S held, -1 = W held
    if (!grounded_ && axisY > 0.f) {
        attackDir_ = AttackDir::Down;
    } else if (axisY < 0.f) {
        attackDir_ = AttackDir::Up;
    } else {
        attackDir_ = AttackDir::Forward;
    }

    if (grounded_ && attackDir_ == AttackDir::Forward && s.lunge > 0.f) {
        vx = static_cast<float>(attackFacing_) * s.lunge;
    }
    animator_.playFromStart(swordAnims_[static_cast<std::size_t>(step)]);
}

void Player::cancelAttack() {
    attackStep_ = -1;
    attackTime_ = 0.f;
    attackQueued_ = false;
    nextComboStep_ = 0;
    comboTimer_ = 0.f;
}

SDL_FRect Player::swordRectAt(SDL_FPoint c, const SwordStep& s, AttackDir dir, int facing) const {
    const float hw = cfg_.bodyRadius;
    const float hh = halfHeight();
    switch (dir) {
    case AttackDir::Up:
        return {c.x - s.arc * 0.5f, c.y - hh - s.reach, s.arc, s.reach};
    case AttackDir::Down:
        return {c.x - s.arc * 0.5f, c.y + hh, s.arc, s.reach};
    case AttackDir::Forward:
        break;
    }
    const float x = facing > 0 ? c.x + hw : c.x - hw - s.reach;
    return {x, c.y - s.arc * 0.5f, s.reach, s.arc};
}

SDL_FPoint Player::knockbackFor(const SwordStep& s) const {
    switch (attackDir_) {
    case AttackDir::Up:
        return {0.f, -std::fabs(s.knockback.x)};
    case AttackDir::Down:
        return {0.f, std::fabs(s.knockback.x)};
    case AttackDir::Forward:
        break;
    }
    return {s.knockback.x * static_cast<float>(attackFacing_), s.knockback.y};
}

std::optional<SwordStrike> Player::activeStrike() const {
    if (!attacking())
        return std::nullopt;
    const SwordStep& s = currentStep();
    if (attackTime_ < s.windup || attackTime_ >= s.windup + s.active)
        return std::nullopt;
    return SwordStrike{swordRectAt(pos_, s, attackDir_, attackFacing_),
                       Hit{s.damage, knockbackFor(s), attackId_}};
}

std::optional<SlashVisual> Player::slashVisual(float alpha) const {
    if (!attacking())
        return std::nullopt;
    const SwordStep& s = currentStep();
    if (attackTime_ < s.windup)
        return std::nullopt;
    const float progress = (attackTime_ - s.windup) / (s.active + sword().slashFade);
    if (progress >= 1.f)
        return std::nullopt;
    return SlashVisual{swordRectAt(renderCenter(alpha), s, attackDir_, attackFacing_), attackDir_,
                       attackFacing_, progress};
}

// ---------------------------------------------------------------------------

void Player::postStep() {
    prev_ = pos_;
    pos_ = toPixels(b2Body_GetPosition(body_));
}

void Player::teleportToFeet(SDL_FPoint feet) {
    const SDL_FPoint center{feet.x, feet.y - halfHeight()};
    b2Body_SetTransform(body_, toMeters(center), b2MakeRot(0.f));
    b2Body_SetLinearVelocity(body_, {0.f, 0.f});
    pos_ = prev_ = center;
    vel_ = {0.f, 0.f};
    jumping_ = false;
    coyote_ = jumpBuffer_ = 0.f;
    airJumpsUsed_ = 0;
    cancelAttack();
    swordCooldown_ = 0.f;
}

SDL_FRect Player::bounds() const {
    return {pos_.x - cfg_.bodyRadius, pos_.y - halfHeight(), cfg_.bodyRadius * 2.f,
            halfHeight() * 2.f};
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

    if (stunned || !abilities_.boomerang)
        return;
    if (!in.pressed(Action::BoomerangThrow))
        return;
    if (boomerangBusy_ || throwCooldown_ > 0.f || attacking())
        return;

    // Throw toward a held direction, otherwise the way we face. W / S tilt it ~30 degrees.
    const float axisX = in.axisX();
    if (axisX != 0.f)
        facingLeft_ = axisX < 0.f;
    const int facing = facingLeft_ ? -1 : 1;
    const float axisY = in.axisY(); // -1 = W held, +1 = S held
    const float dy = axisY < 0.f ? -0.6f : (axisY > 0.f ? 0.6f : 0.f);
    const float len = std::sqrt(1.f + dy * dy);
    pendingThrow_ = BoomerangThrow{{static_cast<float>(facing) / len, dy / len}, facing};

    boomerangBusy_ = true;
    throwTimer_ = data_.boomerang.throwAnimTime;
    if (throwTimer_ > 0.f)
        animator_.playFromStart(anim_.throwing);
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
}

} // namespace pp