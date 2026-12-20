#include "gameplay/TrainingDummy.hpp"

#include "render/HealthBar.hpp"

#include <algorithm>

namespace pp {

void TrainingDummy::update(float dt) {
    flash_ = std::max(0.f, flash_ - dt);
    barTimer_ = std::max(0.f, barTimer_ - dt);

    // Damped spring pulls the wobble back to rest.
    constexpr float kSpring = 400.f, kDamping = 14.f;
    wobbleVel_ += (-kSpring * wobble_ - kDamping * wobbleVel_) * dt;
    wobble_ = std::clamp(wobble_ + wobbleVel_ * dt, -8.f, 8.f);

    if (dead_) {
        respawnTimer_ -= dt;
        if (respawnTimer_ <= 0.f) {
            dead_ = false;
            health_ = kMaxHealth;
            barTimer_ = 0.f;
            wobble_ = wobbleVel_ = 0.f;
        }
    }
}

SDL_FRect TrainingDummy::hurtbox() const {
    if (dead_)
        return {0.f, 0.f, 0.f, 0.f};
    return {feet_.x - kWidth * 0.5f, feet_.y - kHeight, kWidth, kHeight};
}

bool TrainingDummy::takeHit(const Hit& hit) {
    if (dead_ || hit.attackId == lastAttackId_)
        return false; // once per swing
    lastAttackId_ = hit.attackId;
    health_ -= hit.damage;
    flash_ = kFlashTime;
    barTimer_ = kBarTime;
    wobbleVel_ += hit.knockback.x * 0.25f;
    if (health_ <= 0) {
        health_ = 0;
        dead_ = true;
        respawnTimer_ = kRespawnTime;
    }
    return true;
}

void TrainingDummy::render(Renderer& r, const Camera& cam) const {
    if (dead_)
        return;
    const float x = feet_.x + wobble_;
    const SDL_Color torso =
        flash_ > 0.f ? SDL_Color{255, 255, 255, 255} : SDL_Color{205, 175, 110, 255};

    r.fillRect({x - 3.f, feet_.y - 14.f, 6.f, 14.f}, {90, 65, 45, 255}, cam);            // post
    r.fillRect({x - kWidth * 0.5f, feet_.y - kHeight, kWidth, 28.f}, torso, cam);        // body
    r.fillRect({x - 5.f, feet_.y - kHeight + 7.f, 10.f, 10.f}, {200, 60, 50, 255}, cam); // target
    if (barTimer_ > 0.f) {
        drawHealthBar(r, cam, {feet_.x, feet_.y - kHeight - 4.f},
                      static_cast<float>(health_) / static_cast<float>(kMaxHealth));
    }
}

} // namespace pp