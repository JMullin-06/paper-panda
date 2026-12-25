#pragma once
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace pp {

// Which way an attack points, one step per axis: x -1 left / +1 right, y -1 up / +1 down.
struct Aim {
    int x = 0;
    int y = 0;

    bool any() const {
        return x != 0 || y != 0;
    }
    // Takes over every axis `newer` points along, keeping the other. This is how two arrow
    // presses a few ticks apart become one diagonal.
    void merge(Aim newer) {
        if (newer.x != 0)
            x = newer.x;
        if (newer.y != 0)
            y = newer.y;
    }
    // Unit length (diagonals included), or {0, 0} when not aiming.
    SDL_FPoint direction() const {
        const float length = std::sqrt(static_cast<float>(x * x + y * y));
        if (length == 0.f)
            return {0.f, 0.f};
        return {static_cast<float>(x) / length, static_cast<float>(y) / length};
    }
    bool operator==(const Aim&) const = default;
};

// A melee strike's area: a rectangle running from `from` to `to` pixels out of `origin`
// along `dir`, `halfWidth` to each side. Turning it (rather than using an upright box)
// gives all eight directions the same reach.
struct StrikeArea {
    SDL_FPoint origin{};
    SDL_FPoint dir{1.f, 0.f}; // unit length
    float from = 0.f, to = 0.f, halfWidth = 0.f;

    // The point `along` the strike and `across` it (perpendicular).
    SDL_FPoint at(float along, float across) const {
        return {origin.x + dir.x * along - dir.y * across, origin.y + dir.y * along + dir.x * across};
    }
    std::array<SDL_FPoint, 4> corners() const {
        return {at(from, -halfWidth), at(to, -halfWidth), at(to, halfWidth), at(from, halfWidth)};
    }
    SDL_FRect bounds() const {
        const auto c = corners();
        float x0 = c[0].x, x1 = c[0].x, y0 = c[0].y, y1 = c[0].y;
        for (const SDL_FPoint& p : c) {
            x0 = std::min(x0, p.x);
            x1 = std::max(x1, p.x);
            y0 = std::min(y0, p.y);
            y1 = std::max(y1, p.y);
        }
        return {x0, y0, x1 - x0, y1 - y0};
    }
    // Separating-axis test against an upright box. Merely touching does not count.
    bool overlaps(const SDL_FRect& box) const {
        constexpr float kTouch = 0.01f;
        const SDL_FRect b = bounds();
        if (b.x + b.w <= box.x + kTouch || box.x + box.w <= b.x + kTouch || b.y + b.h <= box.y + kTouch ||
            box.y + box.h <= b.y + kTouch)
            return false;
        const float cx = box.x + box.w * 0.5f - origin.x, cy = box.y + box.h * 0.5f - origin.y;
        const float along = cx * dir.x + cy * dir.y;
        const float across = cy * dir.x - cx * dir.y;
        const float alongExtent = (box.w * std::fabs(dir.x) + box.h * std::fabs(dir.y)) * 0.5f;
        const float acrossExtent = (box.w * std::fabs(dir.y) + box.h * std::fabs(dir.x)) * 0.5f;
        return along + alongExtent > from + kTouch && along - alongExtent < to - kTouch &&
               std::fabs(across) < halfWidth + acrossExtent - kTouch;
    }
};

// What a weapon delivers to a target.
struct Hit {
    int damage = 0;
    SDL_FPoint knockback{};     // px/s impulse for the target
    std::uint32_t attackId = 0; // unique per swing, so a target is hit once per attack
    // Which way the weapon was travelling (-1 / +1), when that differs from the way it pushes.
    // Shields judge the side of a hit by this; 0 means "same as the knockback".
    float travelX = 0.f;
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