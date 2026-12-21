#include "gameplay/Collectible.hpp"
#include <cmath>

namespace pp {

namespace {
// A pixel heart: each X is one 3x3 cell.
constexpr const char* kHeart[] = {
    ".XX.XX.",
    "XXXXXXX",
    "XXXXXXX",
    ".XXXXX.",
    "..XXX..",
    "...X...",
};
}  // namespace

void Collectible::render(Renderer& r, const Camera& cam) const {
  if (collected_) return;
  const float bob = std::sin(time_ * 3.f + static_cast<float>(id_)) * 3.f;
  const float pulse = 0.5f + 0.5f * std::sin(time_ * 5.f);
  const float cx = center_.x;
  const float cy = center_.y + bob;

  const SDL_Color tint = kind_ == Kind::Heart ? SDL_Color{230, 70, 70, 255} : SDL_Color{110, 220, 205, 255};
  SDL_Color glow = tint;
  glow.a = static_cast<Uint8>(30.f + pulse * 40.f);
  r.fillRect({cx - 16.f, cy - 16.f, 32.f, 32.f}, glow, cam);

  if (kind_ == Kind::Heart) {
    constexpr float kCell = 3.f;
    const float x0 = std::floor(cx - 10.5f);
    const float y0 = std::floor(cy - 9.f);
    for (int pass = 0; pass < 2; ++pass) {  // pass 0: dark shadow/outline, pass 1: the heart
      const float off = pass == 0 ? 1.f : 0.f;
      const SDL_Color c = pass == 0 ? SDL_Color{70, 25, 30, 255} : SDL_Color{225, 65, 75, 255};
      for (int row = 0; row < 6; ++row) {
        for (int col = 0; col < 7; ++col) {
          if (kHeart[row][col] != 'X') continue;
          r.fillRect({x0 + static_cast<float>(col) * kCell + off, y0 + static_cast<float>(row) * kCell + off,
                      kCell, kCell},
                     c, cam);
        }
      }
    }
    r.fillRect({x0 + 3.f, y0 + 2.f, 3.f, 3.f}, {255, 170, 170, 255}, cam);  // highlight
    return;
  }

  // Relic: a faceted gem.
  const float widths[5] = {4.f, 12.f, 20.f, 12.f, 4.f};
  for (int i = 0; i < 5; ++i) {
    const SDL_Color c = i < 2 ? SDL_Color{190, 250, 240, 255}
                              : (i == 2 ? tint : SDL_Color{70, 150, 150, 255});
    r.fillRect({cx - widths[i] * 0.5f, cy - 10.f + static_cast<float>(i) * 4.f, widths[i], 4.f}, c, cam);
  }
}

}  // namespace pp