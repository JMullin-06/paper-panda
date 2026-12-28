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
                     float time, float scale) {
    // Offsets and sizes are for scale 1, measured from the centre.
    const auto rect = [&](float x, float y, float w, float h, SDL_Color color) {
        r.fillRect({c.x + x * scale, c.y + y * scale, w * scale, h * scale}, color, cam);
    };
    const SDL_Color tint = tintFor(abilityId);
    const float pulse = 0.5f + 0.5f * std::sin(time * 5.f);

    SDL_Color outer = tint;
    outer.a = 35;
    SDL_Color inner = tint;
    inner.a = static_cast<Uint8>(55.f + pulse * 70.f);
    rect(-15.f, -15.f, 30.f, 30.f, outer);
    rect(-11.f, -11.f, 22.f, 22.f, inner);

    if (abilityId == "boomerang") {
        // A "V": two arms meeting at the bottom center.
        for (int i = 0; i < 5; ++i) {
            const float fi = static_cast<float>(i);
            rect(-10.f + fi * 2.5f, -9.f + fi * 3.2f, 4.f, 4.f, {235, 170, 80, 255});
            rect(6.f - fi * 2.5f, -9.f + fi * 3.2f, 4.f, 4.f, {235, 170, 80, 255});
        }
        rect(-3.f, 6.f, 6.f, 5.f, {150, 95, 45, 255});
        return;
    }

    if (abilityId == "doubleJump") {
        // A pair of boots, toes to the right.
        for (const float x : {-11.f, 1.f}) {
            rect(x, -8.f, 6.f, 12.f, {110, 70, 40, 255});  // shaft
            rect(x, 3.f, 10.f, 6.f, {110, 70, 40, 255});   // foot
            rect(x, -8.f, 6.f, 3.f, {110, 220, 255, 255}); // cuff
            rect(x, 9.f, 10.f, 2.f, {235, 238, 245, 255}); // sole
        }
        return;
    }

    rect(-2.f, -10.f, 4.f, 14.f, {235, 238, 245, 255}); // blade
    rect(-6.f, 4.f, 12.f, 3.f, {200, 160, 60, 255});    // guard
    rect(-2.f, 7.f, 4.f, 5.f, {110, 70, 40, 255});      // grip
}

void AbilityPickup::render(Renderer& r, const Camera& cam) const {
    if (collected_)
        return;
    const float bob = std::sin(time_ * 3.f) * 3.f;
    drawAbilityIcon(r, cam, abilityId_, {feet_.x, feet_.y - 18.f + bob}, time_);
}

} // namespace pp