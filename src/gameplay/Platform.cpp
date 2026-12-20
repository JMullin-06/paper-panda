#include "gameplay/Platform.hpp"
#include <algorithm>
#include <cmath>

namespace pp {

namespace {
constexpr float kPpm = PhysicsWorld::kPixelsPerMeter;
constexpr float kFallTime = 0.7f;     // time spent falling before it is "gone"
constexpr float kFallGravity = 1400.f;
}  // namespace

Platform::Platform(PhysicsWorld& world, const PlatformSpec& s) {
  collapsing_ = s.collapsing;
  home_ = {s.rect.x, s.rect.y};
  offset_ = s.offset;
  size_ = {s.rect.w, s.rect.h};
  pos_ = prev_ = home_;
  speed_ = s.speed;
  wait_ = s.wait;
  delay_ = s.delay;
  respawn_ = s.respawn;
  const float dist = std::sqrt(offset_.x * offset_.x + offset_.y * offset_.y);
  travel_ = speed_ > 0.f ? dist / speed_ : 0.f;

  b2BodyDef bd = b2DefaultBodyDef();
  bd.type = collapsing_ ? b2_staticBody : b2_kinematicBody;
  bd.position = {(pos_.x + size_.x * 0.5f) / kPpm, (pos_.y + size_.y * 0.5f) / kPpm};
  bd.enableSleep = false;
  body_ = b2CreateBody(world.id(), &bd);
  const b2Polygon box = b2MakeBox(size_.x * 0.5f / kPpm, size_.y * 0.5f / kPpm);
  const b2ShapeDef sd = makeShapeDef(0.f);
  b2CreatePolygonShape(body_, &sd, &box);
}

SDL_FPoint Platform::pathPos(float t) const {
  if (travel_ <= 0.f) return home_;
  // wait at A, travel A->B, wait at B, travel B->A
  const float cycle = 2.f * (travel_ + wait_);
  const float s = std::fmod(t, cycle);
  float u;
  if (s < wait_) u = 0.f;
  else if (s < wait_ + travel_) u = (s - wait_) / travel_;
  else if (s < 2.f * wait_ + travel_) u = 1.f;
  else u = 1.f - (s - 2.f * wait_ - travel_) / travel_;
  u = u * u * (3.f - 2.f * u);  // ease in and out
  return {home_.x + offset_.x * u, home_.y + offset_.y * u};
}

bool Platform::supports(const SDL_FRect& pb, float playerVy) const {
  if (collapsing_ && state_ != State::Idle && state_ != State::Shaking) return false;
  const SDL_FRect r = rect();
  const float feet = pb.y + pb.h;
  return pb.x + pb.w > r.x + 2.f && pb.x < r.x + r.w - 2.f && std::fabs(feet - r.y) <= 4.f &&
         (playerVy - vel_.y) >= -30.f;  // not jumping off it
}

void Platform::beginTick(float dt, bool riding, const SDL_FRect& pb) {
  anim_ += dt;

  if (!collapsing_) {
    if (travel_ > 0.f) {
      // Aim for where the path will be after this step; Box2D integrates the velocity.
      const SDL_FPoint target = pathPos(time_ + dt);
      vel_ = {(target.x - pos_.x) / dt, (target.y - pos_.y) / dt};
    } else {
      vel_ = {0.f, 0.f};
    }
    b2Body_SetLinearVelocity(body_, {vel_.x / kPpm, vel_.y / kPpm});
    time_ += dt;
    return;
  }

  switch (state_) {
    case State::Idle:
      if (riding) {
        state_ = State::Shaking;
        timer_ = delay_;
      }
      break;
    case State::Shaking:  // still falls if the player hops off: that's the classic rule
      timer_ -= dt;
      if (timer_ <= 0.f) {
        state_ = State::Falling;
        timer_ = kFallTime;
        fallVy_ = 0.f;
        b2Body_Disable(body_);
      }
      break;
    case State::Falling:
      fallVy_ += kFallGravity * dt;
      fallOffset_ += fallVy_ * dt;
      timer_ -= dt;
      if (timer_ <= 0.f) {
        state_ = State::Gone;
        timer_ = respawn_;
      }
      break;
    case State::Gone: {
      timer_ -= dt;
      const SDL_FRect r = rect();
      // Wait until the player is clear so it never reappears inside them.
      if (timer_ <= 0.f && !SDL_HasRectIntersectionFloat(&pb, &r)) {
        state_ = State::Idle;
        fallOffset_ = 0.f;
        b2Body_Enable(body_);
      }
      break;
    }
  }
}

void Platform::endTick() {
  if (collapsing_) {
    delta_ = {0.f, 0.f};
    return;
  }
  const b2Vec2 p = b2Body_GetPosition(body_);
  prev_ = pos_;
  pos_ = {p.x * kPpm - size_.x * 0.5f, p.y * kPpm - size_.y * 0.5f};
  delta_ = {pos_.x - prev_.x, pos_.y - prev_.y};
}

void Platform::render(Renderer& r, const Camera& cam, float alpha) const {
  if (collapsing_) {
    if (state_ == State::Gone) {  // a faint outline hints that it will come back
      r.strokeRect(rect(), {120, 110, 90, 70}, cam);
      return;
    }
    float x = pos_.x, y = pos_.y;
    Uint8 a = 255;
    if (state_ == State::Shaking) x += (static_cast<int>(anim_ * 60.f) % 2 == 0) ? 1.f : -1.f;
    if (state_ == State::Falling) {
      y += fallOffset_;
      a = static_cast<Uint8>(std::clamp(timer_ / kFallTime, 0.f, 1.f) * 255.f);
    }
    r.fillRect({x, y, size_.x, size_.y}, {165, 150, 120, a}, cam);
    r.fillRect({x, y, size_.x, 3.f}, {200, 188, 150, a}, cam);
    for (float cx = x + 10.f; cx < x + size_.x - 4.f; cx += 16.f) {  // cracks
      r.fillRect({cx, y + 3.f, 2.f, size_.y - 3.f}, {110, 98, 80, a}, cam);
    }
    return;
  }

  const float x = prev_.x + (pos_.x - prev_.x) * alpha;
  const float y = prev_.y + (pos_.y - prev_.y) * alpha;
  r.fillRect({x, y, size_.x, size_.y}, {140, 100, 62, 255}, cam);
  r.fillRect({x, y, size_.x, 3.f}, {190, 150, 100, 255}, cam);
  r.fillRect({x, y + size_.y - 2.f, size_.x, 2.f}, {95, 68, 42, 255}, cam);
  for (float px = x + 8.f; px < x + size_.x - 4.f; px += 16.f) {  // plank seams
    r.fillRect({px, y + 3.f, 2.f, size_.y - 5.f}, {100, 72, 46, 255}, cam);
  }
}

}  // namespace pp