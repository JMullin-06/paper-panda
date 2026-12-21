#include "gameplay/Boomerang.hpp"

#include "world/Level.hpp"

#include <algorithm>
#include <cmath>

namespace pp {

namespace {
constexpr float kSpinRate = 22.f; // rad/s, visual only
constexpr float kTrailInterval = 0.025f;
constexpr float kReturnTimeout = 4.f;         // safety: force-catch if it somehow never arrives
constexpr std::uint32_t kIdBit = 0x80000000u; // keeps boomerang ids apart from sword ids
} // namespace

void Boomerang::reset() {
    phase_ = Phase::Idle;
    trailCount_ = 0;
    bounce_.reset();
    wallStrike_.reset();
}

void Boomerang::throwFrom(SDL_FPoint origin, SDL_FPoint dir, int facing) {
    phase_ = Phase::Out;
    pos_ = prev_ = origin;
    dir_ = dir;
    facing_ = facing;
    // Perpendicular that bends the path upward for either facing.
    perp_ = facing > 0 ? SDL_FPoint{dir.y, -dir.x} : SDL_FPoint{-dir.y, dir.x};
    vel_ = {dir.x * cfg_->throwSpeed, dir.y * cfg_->throwSpeed};
    time_ = 0.f;
    returnTime_ = 0.f;
    trailCount_ = 0;
    trailTimer_ = 0.f;
    bounce_.reset();
    wallStrike_.reset();
    ++leg_;
}

void Boomerang::beginReturn() {
    phase_ = Phase::Return;
    returnTime_ = 0.f;
    ++leg_; // new attack id: targets can be hit again on the way back
}

SDL_FRect Boomerang::hitbox() const {
    const float s = cfg_->hitSize;
    return {pos_.x - s * 0.5f, pos_.y - s * 0.5f, s, s};
}

Hit Boomerang::currentHit() const {
    const float sx =
        std::fabs(vel_.x) > 20.f ? (vel_.x > 0.f ? 1.f : -1.f) : static_cast<float>(facing_);
    return Hit{
        cfg_->damage + bonus_, {cfg_->knockback.x * sx, cfg_->knockback.y}, kIdBit | (leg_ & 0x7FFFFFFFu)};
}

std::optional<SDL_FPoint> Boomerang::consumeBounce() {
    const auto b = bounce_;
    bounce_.reset();
    return b;
}

std::optional<Boomerang::WallStrike> Boomerang::consumeWallStrike() {
    const auto s = wallStrike_;
    wallStrike_.reset();
    return s;
}

void Boomerang::pushTrail(SDL_FPoint p) {
    for (int i = kTrail - 1; i > 0; --i)
        trail_[static_cast<std::size_t>(i)] = trail_[static_cast<std::size_t>(i - 1)];
    trail_[0] = p;
    trailCount_ = std::min(trailCount_ + 1, kTrail);
}

bool Boomerang::update(float dt, const Level& level, SDL_FPoint target) {
    if (phase_ == Phase::Idle)
        return false;

    prev_ = pos_;
    time_ += dt;
    angle_ += kSpinRate * dt;
    trailTimer_ -= dt;
    if (trailTimer_ <= 0.f) {
        pushTrail(pos_);
        trailTimer_ = kTrailInterval;
    }

    if (phase_ == Phase::Out) {
        // Decelerate along the throw direction (speed hits ~0 at outTime) while
        // accelerating sideways, which bends the path.
        const float decel = cfg_->throwSpeed / cfg_->outTime;
        vel_.x += (-dir_.x * decel + perp_.x * cfg_->curveAccel) * dt;
        vel_.y += (-dir_.y * decel + perp_.y * cfg_->curveAccel) * dt;
        pos_.x += vel_.x * dt;
        pos_.y += vel_.y * dt;

        if (level.overlapsSolid(hitbox())) {
            wallStrike_ = WallStrike{hitbox(), currentHit()};
            pos_ = prev_; // back out of the wall (or closed gate)
            bounce_ = pos_;
            vel_ = {-vel_.x * 0.4f, -vel_.y * 0.4f};
            beginReturn();
        } else if (time_ >= cfg_->outTime) {
            beginReturn();
        }
        return false;
    }

    // Return: steer toward the player's current position. The sideways velocity
    // from the outbound leg is kept, so the way back is a curve too. Walls are ignored.
    returnTime_ += dt;
    const float tx = target.x - pos_.x;
    const float ty = target.y - pos_.y;
    const float dist = std::sqrt(tx * tx + ty * ty);
    if (dist <= cfg_->catchRadius || returnTime_ >= kReturnTimeout) {
        phase_ = Phase::Idle;
        return true;
    }
    vel_.x += tx / dist * cfg_->returnAccel * dt;
    vel_.y += ty / dist * cfg_->returnAccel * dt;
    const float speed = std::sqrt(vel_.x * vel_.x + vel_.y * vel_.y);
    if (speed > cfg_->returnMaxSpeed) {
        vel_.x *= cfg_->returnMaxSpeed / speed;
        vel_.y *= cfg_->returnMaxSpeed / speed;
    }
    pos_.x += vel_.x * dt;
    pos_.y += vel_.y * dt;
    return false;
}

void Boomerang::render(Renderer& r, const Camera& cam, float alpha) const {
    if (!active())
        return;
    const SDL_FPoint p{prev_.x + (pos_.x - prev_.x) * alpha, prev_.y + (pos_.y - prev_.y) * alpha};

    for (int i = 0; i < trailCount_; ++i) {
        const SDL_FPoint t = trail_[static_cast<std::size_t>(i)];
        const float fade = 1.f - static_cast<float>(i + 1) / static_cast<float>(trailCount_ + 1);
        r.fillRect({t.x - 2.f, t.y - 2.f, 4.f, 4.f},
                   {255, 200, 120, static_cast<Uint8>(fade * 120.f)}, cam);
    }

    // Two arms of a V, spinning around the center.
    const float a1 = angle_;
    const float a2 = angle_ + 1.9f;
    for (int i = 1; i <= 4; ++i) {
        const float d = static_cast<float>(i) * 2.2f;
        r.fillRect({p.x + std::cos(a1) * d - 1.5f, p.y + std::sin(a1) * d - 1.5f, 3.f, 3.f},
                   {235, 170, 80, 255}, cam);
        r.fillRect({p.x + std::cos(a2) * d - 1.5f, p.y + std::sin(a2) * d - 1.5f, 3.f, 3.f},
                   {235, 170, 80, 255}, cam);
    }
    r.fillRect({p.x - 2.f, p.y - 2.f, 4.f, 4.f}, {150, 95, 45, 255}, cam);
}

} // namespace pp