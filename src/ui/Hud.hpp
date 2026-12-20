#pragma once
#include "gameplay/Player.hpp"
#include "render/Renderer.hpp"
#include <string>

namespace pp {

// Screen-space HUD: health and ability slots. Placeholder art (plain rectangles).
void drawHud(Renderer& r, const Player& player, int coins, int logicalW, int logicalH);

// Boss health bar (top center). `reveal` (0..1) animates the bar filling in during the intro.
void drawBossBar(Renderer& r, int logicalW, const std::string& name, float fraction, float reveal,
                 int phase, int phaseCount);

}  // namespace pp