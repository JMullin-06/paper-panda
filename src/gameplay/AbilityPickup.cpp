#include "gameplay/AbilityPickup.hpp"

#include <cmath>

namespace pp {

namespace {
SDL_Color tintFor(std::string_view id) {
    if (id == "sword")
        return {255, 220, 110, 255};
    if (id == "doubleJump")
        return {110, 220, 255, 255};
    if (id == "boomerang")
        return {255, 160, 80, 255};
    return {255, 255, 255, 255};
}
} // namespace

void drawAbilityIcon(Renderer& r, const Camera& cam, std::string_view abilityId, SDL_FPoint c,
                     float time) {
    const SDL_Color tint = tintFor(abilityId);
    const float pulse = 0.5f + 0.5f * std::sin(time * 5.f);

    SDL_Color outer = tint;
    outer.a = 35;
    SDL_Color inner = tint;
    inner.a = static_cast<Uint8>(55.f + pulse * 70.f);
    r.fillRect({c.x - 15.f, c.y - 15.f, 30.f, 30.f}, outer, cam);
    r.fillRect({c.x - 11.f, c.y - 11.f, 22.f, 22.f}, inner, cam);

    if (abilityId == "boomerang") {
        // A "V": two arms meeting at the bottom center.
        for (int i = 0; i < 5; ++i) {
            const float fi = static_cast<float>(i);
            r.fillRect({c.x - 10.f + fi * 2.5f, c.y - 9.f + fi * 3.2f, 4.f, 4.f},
                       {235, 170, 80, 255}, cam);
            r.fillRect({c.x + 6.f - fi * 2.5f, c.y - 9.f + fi * 3.2f, 4.f, 4.f},
                       {235, 170, 80, 255}, cam);
        }
        r.fillRect({c.x - 3.f, c.y + 6.f, 6.f, 5.f}, {150, 95, 45, 255}, cam);
        return;
    }

    if (abilityId == "doubleJump") {
        // A pair of boots, toes to the right.
        for (const float x : {c.x - 11.f, c.x + 1.f}) {
            r.fillRect({x, c.y - 8.f, 6.f, 12.f}, {110, 70, 40, 255}, cam);        // shaft
            r.fillRect({x, c.y + 3.f, 10.f, 6.f}, {110, 70, 40, 255}, cam);        // foot
            r.fillRect({x, c.y - 8.f, 6.f, 3.f}, {110, 220, 255, 255}, cam);       // cuff
            r.fillRect({x, c.y + 9.f, 10.f, 2.f}, {235, 238, 245, 255}, cam);      // sole
        }
        return;
    }

    r.fillRect({c.x - 2.f, c.y - 10.f, 4.f, 14.f}, {235, 238, 245, 255}, cam); // blade
    r.fillRect({c.x - 6.f, c.y + 4.f, 12.f, 3.f}, {200, 160, 60, 255}, cam);   // guard
    r.fillRect({c.x - 2.f, c.y + 7.f, 4.f, 5.f}, {110, 70, 40, 255}, cam);     // grip
}

void AbilityPickup::render(Renderer& r, const Camera& cam) const {
    if (collected_)
        return;
    const float bob = std::sin(time_ * 3.f) * 3.f;
    drawAbilityIcon(r, cam, abilityId_, {feet_.x, feet_.y - 18.f + bob}, time_);
}

} // namespace pp