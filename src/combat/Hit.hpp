#pragma once
#include <SDL3/SDL.h>
#include <cstdint>

namespace pp {

enum class AttackDir { Forward, Up, Down };

// What a weapon delivers to a target.
struct Hit {
    int damage = 0;
    SDL_FPoint knockback{};     // px/s impulse for the target
    std::uint32_t attackId = 0; // unique per swing, so a target is hit once per attack
};

// Anything a weapon can hit: training dummies now, enemies and breakables later.
class Hurtable {
  public:
    virtual ~Hurtable() = default;
    virtual SDL_FRect hurtbox() const = 0;
    // Returns true if the hit landed (false: already hit by this attack, dead, etc.).
    virtual bool takeHit(const Hit& hit) = 0;
};

} // namespace pp