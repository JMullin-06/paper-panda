#pragma once
#include "combat/Hit.hpp"
#include "core/Camera.hpp"
#include "gameplay/BoomerangConfig.hpp"
#include "render/Renderer.hpp"

#include <array>
#include <optional>

namespace pp {

class Level;

// The single in-flight boomerang. It goes out along the throw direction while
// curving sideways, turns, then homes back onto the player. Each leg has its
// own attack id, so a target can be hit once going out and once coming back.
class Boomerang {
  public:
    enum class Phase { Idle, Out, Return };

    // `cfg` must outlive the boomerang.
    explicit Boomerang(const BoomerangConfig& cfg) : cfg_(&cfg) {}
    void setDamageBonus(int bonus) {
        bonus_ = bonus;
    }

    // `dir` must be normalized; `facing` is +1 / -1 and sets the curve side.
    void throwFrom(SDL_FPoint origin, SDL_FPoint dir, int facing);
    // Returns true on the tick it is caught.
    bool update(float dt, const Level& level, SDL_FPoint playerCenter);
    void reset();

    bool active() const {
        return phase_ != Phase::Idle;
    }
    Phase phase() const {
        return phase_;
    }
    SDL_FRect hitbox() const;
    Hit currentHit() const;
    // Set when the outbound leg hit a wall since the last call (for sparks/sound).
    std::optional<SDL_FPoint> consumeBounce();

    // Set when the outbound leg struck something solid: the box where it made
    // contact (before backing out) and that leg's hit. Consumed once.
    struct WallStrike {
        SDL_FRect box;
        Hit hit;
    };
    std::optional<WallStrike> consumeWallStrike();

    void render(Renderer& r, const Camera& cam, float alpha) const;

  private:
    static constexpr int kTrail = 6;

    void beginReturn();
    void pushTrail(SDL_FPoint p);

    const BoomerangConfig* cfg_;
    int bonus_ = 0;
    Phase phase_ = Phase::Idle;
    SDL_FPoint pos_{}, prev_{}, vel_{};
    SDL_FPoint dir_{1.f, 0.f}, perp_{0.f, -1.f};
    int facing_ = 1;
    float time_ = 0.f;
    float returnTime_ = 0.f;
    float angle_ = 0.f;
    std::uint32_t leg_ = 0;
    std::optional<SDL_FPoint> bounce_;
    std::optional<WallStrike> wallStrike_;

    std::array<SDL_FPoint, kTrail> trail_{};
    int trailCount_ = 0;
    float trailTimer_ = 0.f;
};

} // namespace pp