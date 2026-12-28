#pragma once
// The inventory: tabs for weapon slots, skins and items. Only what has been unlocked is listed,
// and a tab with nothing in it is not shown.
#include "gameplay/WeaponInventory.hpp"
#include "input/InputManager.hpp"
#include "progress/Items.hpp"
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "ui/Menu.hpp"
#include "ui/UiTheme.hpp"
#include "ui/screens/TabbedList.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

enum class InvTab { Melee, Ranged, Magic, Skins, Items };

struct InvEntry {
    std::string id; // weapon, skin or item id ("" = default fur)
    std::string name;
    std::string status;
};

// Everything the screen reads.
struct InventoryData {
    const ProgressState& progress;
    const ItemDatabase& items;
    const WeaponCatalog& weapons;
    const WorldDatabase& worlds; // the Adventure Map counts its pieces
    int baseMaxHealth = 5;
};

std::vector<InvEntry> inventoryEntries(InvTab tab, const InventoryData& data);
// The tabs that hold something, in order. Never empty: the default fur is always there.
std::vector<InvTab> inventoryTabs(const InventoryData& data);
// Every weapon, skin, relic and the jump boots.
bool allContentUnlocked(const InventoryData& data);
std::vector<MenuItem> inventoryMenu(InvTab tab, const InventoryData& data);
std::vector<SDL_FRect> inventoryHitRects(int entryCount, int selected, int tabCount);
// Equips the entry. False if it isn't owned or the tab has nothing to equip.
bool equipEntry(InvTab tab, const InvEntry& entry, ProgressState& progress, const WeaponCatalog& weapons);
std::vector<std::string> inventoryDetail(InvTab tab, int row, const InventoryData& data,
                                         const InputManager& input);

struct InventoryLook {
    std::optional<int> pressed; // held down by the mouse button
    std::vector<std::string> detail;
    std::string footer;
    const UiTheme* theme = nullptr; // null: the plain look
};

// The panda preview is drawn on top by the caller, inside kInventoryPreview.
inline constexpr SDL_FRect kInventoryPreview{456.f, 72.f, 160.f, 130.f};
void drawInventory(Renderer& r, InvTab tab, const InventoryData& data, const MenuList& menu,
                   const InventoryLook& look);

} // namespace pp::screens
