#pragma once
// The inventory: tabs for each weapon slot, skins and keepsakes. The MenuList rows are the
// tab's entries, then Back, then one per tab.
#include "gameplay/WeaponInventory.hpp"
#include "input/InputManager.hpp"
#include "progress/Items.hpp"
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "ui/Menu.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

enum class InvTab { Melee, Ranged, Magic, Skins, Keepsakes };
inline constexpr int kInvTabs = 5;

struct InvEntry {
    std::string id; // weapon or skin id ("" = default fur)
    std::string name;
    std::string status;
    bool owned = false;
};

// Everything the screen reads.
struct InventoryData {
    const ProgressState& progress;
    const ItemDatabase& items;
    const WeaponCatalog& weapons;
    int baseMaxHealth = 5;
};

std::vector<InvEntry> inventoryEntries(InvTab tab, const InventoryData& data);
std::vector<MenuItem> inventoryMenu(InvTab tab, const InventoryData& data);
// One area per menu row. Long lists scroll to keep `selected` in view; hidden rows are empty.
std::vector<SDL_FRect> inventoryHitRects(int entryCount, int selected);
// Up and down move through the entries and Back, wrapping.
int stepInventoryRow(int selected, int delta, int entryCount);
// Equips the entry. False if it isn't owned or the tab has nothing to equip.
bool equipEntry(InvTab tab, const InvEntry& entry, ProgressState& progress, const WeaponCatalog& weapons);
std::vector<std::string> inventoryDetail(InvTab tab, int row, const InventoryData& data,
                                         const InputManager& input);

struct InventoryLook {
    std::optional<int> pressed; // held down by the mouse button
    std::vector<std::string> detail;
    std::string footer;
};

// The skin preview is drawn on top by the caller, inside kInventoryPreview.
inline constexpr SDL_FRect kInventoryPreview{440.f, 72.f, 160.f, 130.f};
void drawInventory(Renderer& r, InvTab tab, const InventoryData& data, const MenuList& menu,
                   const InventoryLook& look);

} // namespace pp::screens
