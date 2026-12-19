#include "ui/Hud.hpp"
#include <string_view>
#include <string>

namespace pp {

void drawHud(Renderer& r, const Player& player, int coins, int logicalW, int logicalH) {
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
    if (full) r.fillRect({x + 2.f, kPad + 2.f, 4.f, 3.f}, {255, 170, 150, 255}, screen);

    // Coin counter, top right.
    const std::string text = std::to_string(coins);
    const float textW = static_cast<float>(text.size() * 8);
    const float cx = static_cast<float>(logicalW) - kPad - textW;
    r.drawDebugText(cx, kPad + 3.f, text);
    r.fillRect({cx - 18.f, kPad, 12.f, 14.f}, {120, 80, 20, 255}, screen);
    r.fillRect({cx - 17.f, kPad + 1.f, 10.f, 12.f}, {250, 205, 60, 255}, screen);
  }

  struct Slot {
    std::string_view id;
    SDL_Color tint;
  };
  static constexpr Slot kSlots[] = {
      {"sword", {255, 220, 110, 255}},
      {"doubleJump", {110, 220, 255, 255}},
      {"boomerang", {255, 160, 80, 255}},
  };
  constexpr float kSlot = 12.f;
  const float y = kPad + kHeart + 8.f;
  float x = kPad;
  for (const Slot& s : kSlots) {
    r.fillRect({x - 1.f, y - 1.f, kSlot + 2.f, kSlot + 2.f}, {40, 25, 20, 255}, screen);
    SDL_Color fill = player.abilities().has(s.id) ? s.tint : SDL_Color{70, 62, 58, 255};
    if (s.id == "boomerang" && player.boomerangInFlight()) fill = SDL_Color{120, 90, 60, 255};
    r.fillRect({x, y, kSlot, kSlot}, fill, screen);
    x += kSlot + kGap;
  }
}

}  // namespace pp