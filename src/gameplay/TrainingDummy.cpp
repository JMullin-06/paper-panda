#include "gameplay/TrainingDummy.hpp"

#include "render/HealthBar.hpp"

#include <algorithm>
#include <string>

namespace pp {

void TrainingDummy::update(float dt) {
    flash_ = std::max(0.f, flash_ - dt);
    barTimer_ = std::max(0.f, barTimer_ - dt);
    for (Popup& p : popups_) p.age += dt;
    popups_.erase(std::remove_if(popups_.begin(), popups_.end(),
                                 [](const Popup& p) { return p.age >= kPopupTime; }),
                  popups_.end());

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
    popups_.push_back({hit.damage, 0.f, static_cast<float>((popupCount_++ % 3) - 1) * 10.f});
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
    for (const Popup& p : popups_) {  // damage numbers drift up and fade out
        const float t = p.age / kPopupTime;
        const SDL_FPoint s =
            cam.toScreen(feet_.x + p.xOffset, feet_.y - kHeight - 10.f - 26.f * t);
        const std::string text = std::to_string(p.amount);
        const auto a = static_cast<Uint8>(255.f * (1.f - t * t));
        const float x = s.x - static_cast<float>(text.size() * 4);
        r.drawDebugText(x + 1.f, s.y + 1.f, text, {60, 35, 20, a});  // shadow first
        r.drawDebugText(x, s.y, text, {255, 235, 120, a});
    }
}

} // namespace pp