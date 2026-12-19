#pragma once
#include "gameplay/Player.hpp"
#include "render/Renderer.hpp"

namespace pp {

// Screen-space HUD: health and ability slots. Placeholder art (plain rectangles).
void drawHud(Renderer& r, const Player& player, int coins, int logicalW, int logicalH);
}  // namespace pp