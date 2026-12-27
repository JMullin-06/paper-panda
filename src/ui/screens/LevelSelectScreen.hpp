#pragma once
// An island's level select: a card per level, the last one styled as the boss. The rows stay a
// MenuList (level number minus one, then Back).
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "ui/Menu.hpp"
#include "world/WorldDatabase.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

// One click area per level, then one for Back: the same order as levelItems().
std::vector<SDL_FRect> levelHitRects(int levelCount);
std::vector<MenuItem> levelItems(const WorldDef& world, const ProgressState& progress);
// What the line under the cards says about a level (1-based).
std::string levelDetail(const WorldDef& world, const ProgressState& progress, int levelNumber);

struct LevelSelectLook {
    std::optional<int> pressed; // held down by the mouse button
    std::string footer;
    SDL_Color accent{120, 160, 80, 255};     // from the island's theme
    SDL_Color bossAccent{190, 90, 70, 255};  // from the boss level's theme
};

// Draws over whatever backdrop is already on screen.
void drawLevelSelect(Renderer& r, const WorldDef& world, const ProgressState& progress,
                     const MenuList& menu, const LevelSelectLook& look);

} // namespace pp::screens
