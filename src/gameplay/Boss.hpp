#pragma once
#include "combat/Hit.hpp"
#include "core/Camera.hpp"
#include "gameplay/BossDef.hpp"
#include "render/Renderer.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace pp {

class Level;

// A rectangle that hurts the player right now.
struct DamageZone {
    SDL_FRect rect;
    int damage;
    std::optional<float> sourceX{}; // knock the player away from here, not from the rect's middle
};

// A multi-phase boss driven entirely by its BossDef. Position is the
// bottom-center of its body box; it moves with tile-grid collision like Enemy.
class Boss final : public Hurtable {
  public:
    enum class State { Dormant, Intro, Rest, Telegraph, Active, Recover, Transition, Dying, Dead };

    // Things that happened this tick, for the session's particles, shake and (later) audio.
    struct Cue {
        enum class Type { Roar, Land, WallHit, SpikeLand, Tongue, Death };
        Type type;
        SDL_FPoint pos;
    };

    // `def` must outlive the boss. `arena` is the fight area; `feet` is the spawn point.
    Boss(const BossDef& def, const SDL_FRect& arena, SDL_FPoint feet);

    void start(); // Dormant -> Intro
    void reset(); // back to Dormant at the spawn point, full health
    void update(float dt, const Level& level, const SDL_FRect& playerBounds);
    void render(Renderer& r, const Camera& cam) const;

    // Where the body is, even after death (hurtbox() is empty then).
    SDL_FRect lastBody() const {
        return bodyBox();
    }

    // Hurtable. Hits only land while the boss is in a fightable state.
    SDL_FRect hurtbox() const override;
    bool takeHit(const Hit& hit) override;
    bool dead() const {
        return state_ == State::Dying || state_ == State::Dead;
    }

    State state() const {
        return state_;
    }
    bool defeated() const {
        return state_ == State::Dead;
    }
    const BossDef& def() const {
        return *def_;
    }
    float healthFraction() const {
        return static_cast<float>(health_) / static_cast<float>(def_->maxHealth);
    }
    int phase() const {
        return phase_;
    }
    // The attack being telegraphed, performed or recovered from; nullptr otherwise.
    const BossAttackDef* currentAttack() const {
        const bool busy =
            state_ == State::Telegraph || state_ == State::Active || state_ == State::Recover;
        return busy ? attack_ : nullptr;
    }
    // The tongue's current hitbox while it is out.
    std::optional<SDL_FRect> tongueRect() const;
    int facing() const {
        return facing_;
    }
    float barReveal() const; // 0..1: how much of the health bar has "filled in"

    std::vector<DamageZone> damageZones() const;
    std::vector<Cue> takeCues() {
        return std::exchange(cues_, {});
    }

  private:
    struct Hazard {
        enum class Kind { Wave, Spike };
        Kind kind;
        SDL_FRect rect;
        SDL_FPoint vel;
        int damage;
        float life;
    };

    SDL_FRect bodyBox() const {
        return {x_ - def_->width * 0.5f, y_ - def_->height, def_->width, def_->height};
    }
    SDL_FPoint center() const {
        return {x_, y_ - def_->height * 0.5f};
    }
    float scale() const {
        return def_->phases[static_cast<std::size_t>(phase_)].speedScale;
    }
    int phaseFor(float fraction) const;
    void enter(State s, float duration = 0.f) {
        state_ = s;
        stateTime_ = 0.f;
        stateDuration_ = duration;
    }
    void faceToward(float x) {
        if (x > x_ + 4.f)
            facing_ = 1;
        else if (x < x_ - 4.f)
            facing_ = -1;
    }

    void beginAttack(float playerX);
    void beginActive();
    void afterMove(const Level& level, bool hitWall);
    void extendTongue(const Level& level);
    SDL_FRect tongueBox(float length) const;
    void chooseRainLanes(float playerX);
    void spawnWaves();
    void spawnSpike(float x);
    void updateHazards(float dt, const Level& level);
    bool moveX(const Level& level, float dx); // true if it hit a wall or the arena edge
    void moveY(const Level& level, float dy);

    void drawWarden(Renderer& r, const Camera& cam, SDL_Color body) const;
    void drawFrog(Renderer& r, const Camera& cam, SDL_Color body) const;
    void drawTelegraph(Renderer& r, const Camera& cam) const;
    void drawLanes(Renderer& r, const Camera& cam, std::size_t from, SDL_Color color) const;

    const BossDef* def_;
    SDL_FRect arena_;
    SDL_FPoint home_;
    float x_ = 0.f, y_ = 0.f;
    float vx_ = 0.f, vy_ = 0.f;
    int facing_ = -1;
    bool grounded_ = false;
    bool airborne_ = false; // slam / leap: has left the ground
    bool stunned_ = false;  // dazed after a charge into a wall

    State state_ = State::Dormant;
    float stateTime_ = 0.f;
    float stateDuration_ = 0.f;
    int health_ = 0;
    int phase_ = 0;
    int attackIdx_ = 0;
    const BossAttackDef* attack_ = nullptr;
    float markX_ = 0.f; // slam / leap landing spot
    float tongueLen_ = 0.f;
    std::vector<float> rainXs_; // spike lanes
    int rainSpawned_ = 0;
    float flash_ = 0.f;
    float deathCueTimer_ = 0.f;
    std::uint32_t lastAttackId_ = 0;

    std::vector<Hazard> hazards_;
    std::vector<Cue> cues_;
    std::mt19937 rng_;
};

} // namespace pp