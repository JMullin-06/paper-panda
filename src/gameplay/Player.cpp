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

// Placeholder sheet frames: 0-3 walk cycle, 1 = jump pose, 2 = fall pose.
constexpr Animation kIdle{0, 1, 1.f, true};
constexpr Animation kWalk{0, 4, 8.f, true};
constexpr Animation kSprint{0, 4, 14.f, true};
constexpr Animation kJump{1, 1, 1.f, true};
constexpr Animation kFall{2, 1, 1.f, true};

float moveToward(float v, float target, float maxDelta) {
  if (v < target) return std::min(v + maxDelta, target);
  return std::max(v - maxDelta, target);
}

b2Vec2 toMeters(SDL_FPoint p) { return {p.x / kPpm, p.y / kPpm}; }
SDL_FPoint toPixels(b2Vec2 v) { return {v.x * kPpm, v.y * kPpm}; }
}  // namespace

Player::Player(PhysicsWorld& world, const PlayerConfig& config, SDL_FPoint feet) : cfg_(config) {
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

void Player::update(const InputManager& in, float dt) {
  const b2Vec2 v = b2Body_GetLinearVelocity(body_);
  float vx = v.x * kPpm;
  float vy = v.y * kPpm;

  // --- State and timers ----------------------------------------------------
  grounded_ = vy > -kRisingEpsilon && touchingGround();

  if (in.pressed(Action::Jump)) {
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
  if (jumpBuffer_ > 0.f && coyote_ > 0.f) {
    // Ground jump (or within coyote time after leaving a ledge). Consumes both
    // timers so one press can never produce two jumps.
    vy = -cfg_.jumpSpeed;
    jumpBuffer_ = 0.f;
    coyote_ = 0.f;
    jumping_ = true;
  } else if (in.pressed(Action::Jump) && abilities_.doubleJump &&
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

  // --- Horizontal movement -------------------------------------------------
  const float axis = in.axisX();
  const float maxSpeed = in.down(Action::Sprint) ? cfg_.sprintSpeed : cfg_.runSpeed;
  float rate;
  if (axis == 0.f || vx * axis < 0.f) {
    rate = grounded_ ? cfg_.groundDecel : cfg_.airDecel;  // stopping or turning around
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
  if (axis < 0.f) facingLeft_ = true;
  else if (axis > 0.f) facingLeft_ = false;

  if (!grounded_) {
    animator_.play(vy < 0.f ? kJump : kFall);
  } else if (std::fabs(vx) > 5.f) {
    animator_.play(std::fabs(vx) > cfg_.runSpeed + 10.f ? kSprint : kWalk);
  } else {
    animator_.play(kIdle);
  }
  animator_.update(dt);
}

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
}

SDL_FPoint Player::renderCenter(float alpha) const {
  return {prev_.x + (pos_.x - prev_.x) * alpha, prev_.y + (pos_.y - prev_.y) * alpha};
}

SDL_FPoint Player::spritePosition(float alpha) const {
  // Align the sprite's bottom edge with the bottom of the collision capsule.
  const SDL_FPoint c = renderCenter(alpha);
  return {c.x - kSpriteSize * 0.5f, c.y + halfHeight() - kSpriteSize};
}

SDL_FRect Player::bounds() const {
  return {pos_.x - cfg_.bodyRadius, pos_.y - halfHeight(), cfg_.bodyRadius * 2.f,
          halfHeight() * 2.f};
}
}  // namespace pp