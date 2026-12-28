#pragma once
// An island's level select: one card per level, all alike. The rows stay a MenuList (level
// number minus one, then Back).
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "render/Theme.hpp"
#include "ui/Menu.hpp"
#include "world/WorldDatabase.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

// One island's selection art, loaded from the folder its theme names (written by
// tools/make_level_select_art.py). Every island uses the same file names.
struct LevelSelectArt {
    // Throws if a file is missing.
    LevelSelectArt(Renderer& renderer, const SelectDef& def, int levelCount);

    SelectDef colors;
    Texture title, card, cardLocked, select, plate, lock, seal;
    Texture statusNew, statusDone, statusLocked, statusSoon;
    std::vector<Texture> pictures, badges; // per level
};

// One click area per level, then one for Back: the same order as levelItems().
std::vector<SDL_FRect> levelHitRects(int levelCount);
std::vector<MenuItem> levelItems(const WorldDef& world, const ProgressState& progress);
// What the line under the cards says about a level (1-based).
std::string levelDetail(const WorldDef& world, const ProgressState& progress, int levelNumber);

struct LevelSelectLook {
    std::optional<int> pressed; // held down by the mouse button
    std::string footer;
    SDL_Color accent{120, 160, 80, 255};  // for an island without art of its own
    const LevelSelectArt* art = nullptr;
};

// Draws over whatever backdrop is already on screen.
void drawLevelSelect(Renderer& r, const WorldDef& world, const ProgressState& progress,
                     const MenuList& menu, const LevelSelectLook& look);

} // namespace pp::screens
