#include "gameplay/Boomerang.hpp"
#include "render/CombatFx.hpp"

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
    // Both legs knock the target away from the thrower: coming back, that is against the flight,
    // so the return hit doesn't undo the outbound one. Shields still judge by the flight. A (near)
    // vertical flight has no sideways push, so like an up or down sword strike it gets past them.
    float x = dir_.x;
    if (phase_ == Phase::Return) {
        const float speed = std::sqrt(vel_.x * vel_.x + vel_.y * vel_.y);
        x = speed > 0.f ? vel_.x / speed : static_cast<float>(-facing_);
    }
    const float sx = std::fabs(x) > 0.3f ? (x > 0.f ? 1.f : -1.f) : 0.f;
    const float away = phase_ == Phase::Return ? -sx : sx;
    return Hit{cfg_->damage + bonus_,
               {cfg_->knockback.x * away, cfg_->knockback.y},
               kIdBit | (leg_ & 0x7FFFFFFFu),
               sx};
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
        // Straight along the throw direction, slowing to a stop at outTime.
        const float decel = cfg_->throwSpeed / cfg_->outTime;
        vel_.x -= dir_.x * decel * dt;
        vel_.y -= dir_.y * decel * dt;
        pos_.x += vel_.x * dt;
        pos_.y += vel_.y * dt;

        if (level.overlapsSolid(hitbox())) {
            wallStrike_ = WallStrike{hitbox(), currentHit()};
            pos_ = prev_; // back out of the wall (or closed gate)
            bounce_ = pos_;
            beginReturn();
        } else if (time_ >= cfg_->outTime) {
            beginReturn();
        }
        return false;
    }

    // Return: always aimed straight at the player's current position, so it can't orbit.
    // Walls are ignored.
    returnTime_ += dt;
    const float tx = target.x - pos_.x;
    const float ty = target.y - pos_.y;
    const float dist = std::sqrt(tx * tx + ty * ty);
    const float speed = std::min(cfg_->returnMaxSpeed, cfg_->returnStartSpeed + cfg_->returnAccel * returnTime_);
    // Caught if this tick's step reaches the catch zone, so it can never jump past you.
    if (dist <= cfg_->catchRadius + speed * dt || returnTime_ >= kReturnTimeout) {
        phase_ = Phase::Idle;
        return true;
    }
    vel_ = {tx / dist * speed, ty / dist * speed};
    pos_.x += vel_.x * dt;
    pos_.y += vel_.y * dt;
    return false;
}

void Boomerang::render(Renderer& r, const Camera& cam, float alpha) const {
    if (!active())
        return;
    const SDL_FPoint p{prev_.x + (pos_.x - prev_.x) * alpha, prev_.y + (pos_.y - prev_.y) * alpha};

    // Amber going out, cyan coming home, so you can tell at a glance when it is on its way back.
    const SDL_Color leg = phase_ == Phase::Return ? fx::kTrailBack : fx::kTrailOut;
    for (int i = trailCount_ - 1; i >= 0; --i) {
        const SDL_FPoint t = trail_[static_cast<std::size_t>(i)];
        const float fade = 1.f - static_cast<float>(i + 1) / static_cast<float>(trailCount_ + 1);
        const float size = 3.f + 6.f * fade;
        SDL_Color c = leg;
        c.a = static_cast<Uint8>(80.f + fade * 160.f);
        r.fillRect({t.x - size * 0.5f, t.y - size * 0.5f, size, size}, c, cam);
    }

    // Two arms of a V, spinning around the center.
    const float a1 = angle_;
    const float a2 = angle_ + 1.9f;
    for (const bool inner : {false, true}) {
        const float size = inner ? 3.f : 6.f;
        const SDL_Color color = inner ? SDL_Color{235, 170, 80, 255} : fx::kEdge;
        for (int i = 0; i <= 4; ++i) {
            const float d = static_cast<float>(i) * 2.2f;
            for (const float a : {a1, a2}) {
                r.fillRect({p.x + std::cos(a) * d - size * 0.5f, p.y + std::sin(a) * d - size * 0.5f,
                            size, size},
                           color, cam);
            }
        }
    }
    r.fillRect({p.x - 2.f, p.y - 2.f, 4.f, 4.f}, {150, 95, 45, 255}, cam);
}

} // namespace pp