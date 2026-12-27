#pragma once
#include "gameplay/Player.hpp"
#include "render/Renderer.hpp"

#include <string>

namespace pp {

// Screen-space HUD: health and ability slots. Placeholder art (plain rectangles).
void drawHud(Renderer& r, const Player& player, int logicalW, int logicalH);

// How a HUD counter reads: a plain number.
std::string counterText(int count);

// Coin and relic totals, top right. Drawn over every screen.
void drawCounters(Renderer& r, int coins, int relicsFound, int logicalW);

// Boss health bar (top center). `reveal` (0..1) animates the bar filling in during the intro.
void drawBossBar(Renderer& r, int logicalW, const std::string& name, float fraction, float reveal,
                 int phase, int phaseCount);

// Teaching message at the bottom of the screen; "\n" in `text` starts a new line.
void drawHint(Renderer& r, const std::string& text, int logicalW, int logicalH);

} // namespace pp