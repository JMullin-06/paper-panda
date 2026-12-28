#include "ui/Hud.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace pp {

void drawBossBar(Renderer& r, int logicalW, const std::string& name, float fraction, float reveal,
                 int phase, int phaseCount) {
    const Camera screen{static_cast<float>(logicalW), 360.f};
    constexpr float kBarW = 320.f, kBarH = 10.f, kY = 26.f;
    const float w = static_cast<float>(logicalW);
    const float x = (w - kBarW) * 0.5f;

    r.drawLabel((w - static_cast<float>(name.size() * 8)) * 0.5f, 12.f, name);
    r.fillRect({x - 2.f, kY - 2.f, kBarW + 4.f, kBarH + 4.f}, {30, 20, 15, 255}, screen);
    r.fillRect({x, kY, kBarW, kBarH}, {70, 40, 40, 255}, screen);
    const float fill = std::clamp(std::min(fraction, reveal), 0.f, 1.f);
    r.fillRect({x, kY, kBarW * fill, kBarH}, {200, 60, 50, 255}, screen);

    // Phase pips under the bar: one per phase, filled up to the current one.
    constexpr float kPip = 6.f, kGap = 4.f;
    const float pipsW = static_cast<float>(phaseCount) * (kPip + kGap) - kGap;
    float px = (w - pipsW) * 0.5f;
    for (int i = 0; i < phaseCount; ++i) {
        const SDL_Color c = i <= phase ? SDL_Color{230, 190, 70, 255} : SDL_Color{90, 80, 75, 255};
        r.fillRect({px, kY + kBarH + 5.f, kPip, kPip}, c, screen);
        px += kPip + kGap;
    }
}

std::string counterText(int count) {
    return std::to_string(count);
}

void drawCounters(Renderer& r, int coins, int relicsFound, int logicalW) {
    const Camera screen{static_cast<float>(logicalW), 360.f};
    constexpr float kPad = 8.f;
    const std::string coinText = counterText(coins);
    const std::string relicText = counterText(relicsFound);
    // Both rows share a left edge for their icons, so they line up as the numbers grow.
    const float textW = static_cast<float>(std::max(coinText.size(), relicText.size()) * 8);
    const float x = static_cast<float>(logicalW) - kPad - textW;

    r.drawLabel(x, kPad + 3.f, coinText);
    r.fillRect({x - 18.f, kPad, 12.f, 14.f}, {120, 80, 20, 255}, screen);
    r.fillRect({x - 17.f, kPad + 1.f, 10.f, 12.f}, {250, 205, 60, 255}, screen);

    // Relic: a violet gem.
    const float gx = x - 12.f, gy = kPad + 20.f;
    r.drawLabel(x, gy + 3.f, relicText);
    for (const bool inner : {false, true}) {
        const float grow = inner ? 0.f : 1.f;
        const SDL_Color c = inner ? SDL_Color{190, 140, 255, 255} : SDL_Color{50, 30, 70, 255};
        for (int row = 0; row < 7; ++row) {
            const float half = static_cast<float>(row < 3 ? 3 + row * 2 : 13 - row * 2) * 0.5f;
            const float top = gy + static_cast<float>(row) * 2.f;
            r.fillRect({gx - half - grow, top - grow, 2.f * (half + grow), 2.f + 2.f * grow}, c,
                       screen);
        }
    }
}

void drawHud(Renderer& r, const Player& player, int logicalW, int logicalH) {
    // A camera at (0,0) makes world-space draw calls behave as screen space.
    const Camera screen{static_cast<float>(logicalW), static_cast<float>(logicalH)};
    constexpr float kPad = 8.f;
    constexpr float kHeart = 14.f;
    constexpr float kGap = 4.f;

    for (int i = 0; i < player.maxHealth(); ++i) {
        const float x = kPad + static_cast<float>(i) * (kHeart + kGap);
        const bool full = i < player.health();
        r.fillRect({x - 1.f, kPad - 1.f, kHeart + 2.f, kHeart + 2.f}, {40, 25, 20, 255}, screen);
        r.fillRect({x, kPad, kHeart, kHeart},
                   full ? SDL_Color{210, 60, 50, 255} : SDL_Color{90, 80, 75, 255}, screen);
        if (full)
            r.fillRect({x + 2.f, kPad + 2.f, 4.f, 3.f}, {255, 170, 150, 255}, screen);
    }

    // Weapon slots 1-3 (the active one is framed), then the jump boots.
    static constexpr SDL_Color kTints[kWeaponSlots] = {
        {255, 220, 110, 255}, {255, 160, 80, 255}, {190, 140, 255, 255}};
    constexpr float kSlot = 16.f;
    const float y = kPad + kHeart + 8.f;
    float x = kPad;
    for (std::size_t i = 0; i < kWeaponSlots; ++i) {
        const auto slot = static_cast<WeaponSlot>(i);
        const bool owned = player.weaponAvailable(slot);
        const bool active = owned && player.activeSlot() == slot;
        const float frame = active ? 2.f : 1.f;
        r.fillRect({x - frame, y - frame, kSlot + 2.f * frame, kSlot + 2.f * frame},
                   active ? SDL_Color{255, 255, 255, 255} : SDL_Color{40, 25, 20, 255}, screen);
        SDL_Color fill = owned ? kTints[i] : SDL_Color{70, 62, 58, 255};
        if (slot == WeaponSlot::Ranged && player.boomerangInFlight())
            fill = SDL_Color{120, 90, 60, 255};
        r.fillRect({x, y, kSlot, kSlot}, fill, screen);
        r.drawDebugText(x + 4.f, y + 4.f, std::to_string(i + 1), {40, 25, 20, 255});
        x += kSlot + kGap + 2.f;
    }
    r.fillRect({x + 3.f, y + 1.f, 14.f, 14.f}, {40, 25, 20, 255}, screen);
    r.fillRect({x + 4.f, y + 2.f, 12.f, 12.f},
               player.abilities().doubleJump ? SDL_Color{110, 220, 255, 255} : SDL_Color{70, 62, 58, 255}, screen);

    if (player.weaponAvailable(player.activeSlot()))
        r.drawLabel(kPad, y + kSlot + 6.f, player.weapon(player.activeSlot())->name);
}

void drawHint(Renderer& r, const std::string& text, int logicalW, int logicalH) {
  std::vector<std::string> lines;
  std::size_t start = 0;
  for (;;) {
    const std::size_t nl = text.find('\n', start);
    lines.push_back(text.substr(start, nl == std::string::npos ? nl : nl - start));
    if (nl == std::string::npos) break;
    start = nl + 1;
  }
  constexpr float kLineH = 14.f;
  float y = static_cast<float>(logicalH) - 22.f - kLineH * static_cast<float>(lines.size() - 1);
  for (const std::string& line : lines) {
    r.drawLabel((static_cast<float>(logicalW) - static_cast<float>(line.size() * 8)) * 0.5f, y, line);
    y += kLineH;
  }
}

} // namespace pp