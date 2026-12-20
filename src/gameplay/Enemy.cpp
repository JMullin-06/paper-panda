#include "gameplay/Enemy.hpp"

#include "render/HealthBar.hpp"
#include "world/Level.hpp"

#include <algorithm>
#include <cmath>

namespace pp {

namespace {
constexpr float kGravity = 1800.f;
constexpr float kMaxFall = 700.f;
constexpr float kFriction = 700.f; // horizontal slowdown while hurt/dead
constexpr float kSkin = 0.01f;     // gap kept after snapping to a tile edge
constexpr float kBarShowTime = 3.f;
constexpr float kFallKillMargin = 64.f;

float moveToward(float v, float target, float maxDelta) {
    if (v < target)
        return std::min(v + maxDelta, target);
    return std::max(v - maxDelta, target);
}

void drawExclaim(Renderer& r, const Camera& cam, float cx, float topY, SDL_Color c) {
    r.fillRect({cx - 1.f, topY, 3.f, 7.f}, c, cam);
    r.fillRect({cx - 1.f, topY + 9.f, 3.f, 3.f}, c, cam);
}
} // namespace

Enemy::Enemy(const EnemyDef& def, SDL_FPoint feet) : def_(&def), home_(feet) {
    reset();
}

void Enemy::reset() {
    x_ = home_.x;
    y_ = home_.y;
    vx_ = vy_ = 0.f;
    facing_ = 1;
    grounded_ = false;
    health_ = def_->maxHealth;
    attackCooldown_ = flash_ = barTimer_ = 0.f;
    lastAttackId_ = 0;
    enterState(State::Idle);
}

bool Enemy::attackActive() const {
    return state_ == State::Attack && stateTime_ >= def_->attackWindup &&
           stateTime_ < def_->attackWindup + def_->attackActive;
}

bool Enemy::engaged() const {
    return state_ == State::Detect || state_ == State::Chase || state_ == State::Attack;
}

int Enemy::contactDamage() const {
    return (attackActive() && def_->lungeDamage > 0) ? def_->lungeDamage : def_->contactDamage;
}

SDL_FRect Enemy::hurtbox() const {
    if (state_ == State::Dead)
        return {0.f, 0.f, 0.f, 0.f};
    return bodyBox();
}

bool Enemy::takeHit(const Hit& hit) {
    if (state_ == State::Dead || hit.attackId == lastAttackId_)
        return false; // once per swing
    lastAttackId_ = hit.attackId;
    health_ -= hit.damage;
    flash_ = 0.10f;
    barTimer_ = kBarShowTime;

    const float k = 1.f - def_->knockbackResist;
    vx_ = hit.knockback.x * k;
    if (hit.knockback.y != 0.f)
        vy_ = hit.knockback.y * k;

    if (health_ <= 0) {
        health_ = 0;
        enterState(State::Dead);
    } else {
        enterState(State::Hurt);
    }
    return true;
}

bool Enemy::ledgeAhead(const Level& level, int dir) const {
    // A thin probe just past the leading edge, slightly below the feet.
    const float px = x_ + static_cast<float>(dir) * (def_->width * 0.5f + 2.f);
    return !level.overlapsSolid({px, y_ + 2.f, 1.f, 4.f});
}

bool Enemy::moveX(const Level& level, float dx) {
    if (dx == 0.f)
        return false;
    x_ += dx;
    const SDL_FRect b = bodyBox();
    if (!level.overlapsSolid(b))
        return false;
    const float tw = level.tileW();
    if (dx > 0.f) {
        x_ = std::floor((b.x + b.w) / tw) * tw - def_->width * 0.5f - kSkin;
    } else {
        x_ = (std::floor(b.x / tw) + 1.f) * tw + def_->width * 0.5f + kSkin;
    }
    vx_ = 0.f;
    return true;
}

void Enemy::moveY(const Level& level, float dy) {
    grounded_ = false;
    if (dy == 0.f)
        return;
    y_ += dy;
    const SDL_FRect b = bodyBox();
    if (!level.overlapsSolid(b))
        return;
    const float th = level.tileH();
    if (dy > 0.f) {
        y_ = std::floor((b.y + b.h) / th) * th - kSkin;
        grounded_ = true;
    } else {
        y_ = (std::floor(b.y / th) + 1.f) * th + def_->height + kSkin;
    }
    vy_ = 0.f;
}

void Enemy::update(float dt, const Level& level, const SDL_FRect& pb) {
    flash_ = std::max(0.f, flash_ - dt);
    barTimer_ = std::max(0.f, barTimer_ - dt);
    attackCooldown_ = std::max(0.f, attackCooldown_ - dt);
    stateTime_ += dt;

    const float dx = (pb.x + pb.w * 0.5f) - x_;
    const float dy = (pb.y + pb.h) - y_;
    const bool near = std::fabs(dx) <= def_->detectRange && std::fabs(dy) <= def_->detectHeight;
    const bool tracking =
        std::fabs(dx) <= def_->loseRange && std::fabs(dy) <= def_->detectHeight * 1.5f;

    switch (state_) {
    case State::Idle:
        vx_ = 0.f;
        if (near)
            enterState(State::Detect);
        else if (stateTime_ >= def_->idleTime)
            enterState(State::Patrol);
        break;
    case State::Patrol:
        vx_ = static_cast<float>(facing_) * def_->patrolSpeed;
        if (near) {
            vx_ = 0.f;
            enterState(State::Detect);
        }
        break;
    case State::Detect:
        vx_ = 0.f;
        faceToward(dx);
        if (stateTime_ >= def_->reactionTime)
            enterState(near ? State::Chase : State::Idle);
        break;
    case State::Chase:
        faceToward(dx);
        vx_ = static_cast<float>(facing_) * def_->chaseSpeed;
        if (!tracking) {
            vx_ = 0.f;
            enterState(State::Idle);
        } else if (def_->attackRange > 0.f && attackCooldown_ <= 0.f &&
                   std::fabs(dx) <= def_->attackRange && std::fabs(dy) <= def_->detectHeight) {
            vx_ = 0.f;
            enterState(State::Attack);
        }
        break;
    case State::Attack: {
        // Facing is locked for the whole attack, so the lunge can be dodged.
        const float tActive = def_->attackWindup;
        const float tRecover = tActive + def_->attackActive;
        const float tEnd = tRecover + def_->attackRecovery;
        const float t = stateTime_;
        vx_ = (t >= tActive && t < tRecover) ? static_cast<float>(facing_) * def_->lungeSpeed : 0.f;
        if (t >= tEnd) {
            attackCooldown_ = def_->attackCooldown;
            enterState(State::Chase);
        }
        break;
    }
    case State::Hurt:
        vx_ = moveToward(vx_, 0.f, kFriction * dt);
        if (stateTime_ >= def_->hurtStun)
            enterState(State::Chase);
        break;
    case State::Dead:
        vx_ = moveToward(vx_, 0.f, kFriction * dt);
        break;
    }

    // Walking states stop (or turn, when patrolling) instead of walking off ledges.
    bool turnAround = false;
    const bool walking =
        state_ == State::Patrol || state_ == State::Chase || state_ == State::Attack;
    if (walking && grounded_ && def_->avoidLedges && vx_ != 0.f &&
        ledgeAhead(level, vx_ > 0.f ? 1 : -1)) {
        vx_ = 0.f;
        turnAround = true;
    }

    vy_ = std::min(vy_ + kGravity * dt, kMaxFall);
    const bool hitWall = moveX(level, vx_ * dt);
    moveY(level, vy_ * dt);

    if (state_ == State::Patrol && (turnAround || hitWall)) {
        facing_ = -facing_;
        enterState(State::Idle);
    }

    // Fell out of the world: remove it quietly.
    if (state_ != State::Dead && y_ > level.heightPx() + kFallKillMargin) {
        health_ = 0;
        enterState(State::Dead);
        stateTime_ = def_->deathTime;
    }
}

void Enemy::render(Renderer& r, const Camera& cam) const {
    const SDL_FRect b = bodyBox();

    if (state_ == State::Dead) {
        // Placeholder death animation: squash flat and fade out.
        const float t = std::clamp(stateTime_ / def_->deathTime, 0.f, 1.f);
        if (t >= 1.f)
            return;
        const float h = def_->height * (1.f - 0.7f * t);
        SDL_Color c = def_->color;
        c.a = static_cast<Uint8>((1.f - t) * 255.f);
        r.fillRect({b.x - t * 4.f, y_ - h, b.w + t * 8.f, h}, c, cam);
        return;
    }

    SDL_Color body = def_->color;
    const bool windup = state_ == State::Attack && stateTime_ < def_->attackWindup;
    if (flash_ > 0.f) {
        body = {255, 255, 255, 255};
    } else if (windup) {
        // Flickering telegraph so the lunge is readable.
        body = (static_cast<int>(stateTime_ * 16.f) % 2 == 0) ? SDL_Color{255, 140, 70, 255}
                                                              : SDL_Color{255, 90, 60, 255};
    }
    r.fillRect(b, body, cam);
    r.fillRect({b.x, b.y + b.h * 0.7f, b.w, b.h * 0.3f}, {40, 30, 25, 90}, cam); // belly shade

    // Eye on the facing side.
    const float ex = facing_ > 0 ? b.x + b.w - 8.f : b.x + 3.f;
    r.fillRect({ex, b.y + 4.f, 5.f, 5.f}, {255, 255, 255, 255}, cam);
    r.fillRect({ex + (facing_ > 0 ? 2.f : 1.f), b.y + 5.f, 2.f, 3.f}, {30, 20, 20, 255}, cam);

    if (state_ == State::Detect)
        drawExclaim(r, cam, x_, b.y - 16.f, {250, 220, 70, 255});
    if (windup)
        drawExclaim(r, cam, x_, b.y - 16.f, {230, 50, 40, 255});

    const bool showBar = health_ < def_->maxHealth && (barTimer_ > 0.f || engaged());
    if (showBar) {
        drawHealthBar(r, cam, {x_, b.y - (windup || state_ == State::Detect ? 18.f : 4.f)},
                      static_cast<float>(health_) / static_cast<float>(def_->maxHealth),
                      std::clamp(def_->width + 4.f, 20.f, 40.f));
    }
}

} // namespace pp