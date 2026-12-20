#pragma once
#include "combat/Hit.hpp"
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <cstdint>

namespace pp {

// Non-solid practice target: takes hits, shows a health bar after being hit,
// wobbles, "dies" at 0 HP and respawns a couple of seconds later.
class TrainingDummy final : public Hurtable {
  public:
    static constexpr int kMaxHealth = 60;
    static constexpr float kWidth = 24.f;
    static constexpr float kHeight = 40.f;

    explicit TrainingDummy(SDL_FPoint feet) : feet_(feet), health_(kMaxHealth) {}

    void update(float dt);
    void render(Renderer& r, const Camera& cam) const;

    SDL_FRect hurtbox() const override;
    bool takeHit(const Hit& hit) override;
    bool dead() const {
        return dead_;
    }

  private:
    static constexpr float kFlashTime = 0.10f;
    static constexpr float kBarTime = 3.0f;
    static constexpr float kRespawnTime = 2.0f;

    SDL_FPoint feet_;
    int health_;
    bool dead_ = false;
    float flash_ = 0.f;
    float barTimer_ = 0.f;
    float respawnTimer_ = 0.f;
    float wobble_ = 0.f, wobbleVel_ = 0.f; // damped spring, px
    std::uint32_t lastAttackId_ = 0;
};

} // namespace pp