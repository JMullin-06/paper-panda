#pragma once
#include "input/InputManager.hpp"
#include "progress/Items.hpp"
#include "progress/ProgressState.hpp"
#include "ui/Menu.hpp"

#include <string>
#include <vector>

// The inventory, coin shop and cosmetics screens: what they list and what their rows do.
// No window, sound or saving here; Game does those.
namespace pp::screens {

enum InventoryRow {
    kInvSword,
    kInvBoots,
    kInvBoomerang,
    kInvHearts,
    kInvRelics,
    kInvCosmetics,
    kInvShop,
    kInvBack
};

std::vector<MenuItem> inventoryItems(const ProgressState& progress, const ItemDatabase& items);
std::vector<MenuItem> shopItems(const ProgressState& progress, const ItemDatabase& items);
std::vector<MenuItem> cosmeticItems(const ProgressState& progress, const ItemDatabase& items);

std::vector<std::string> inventoryDetail(int row, const ProgressState& progress, const ItemDatabase& items,
                                         const InputManager& input, int baseMaxHealth);
std::vector<std::string> shopDetail(int row, const ProgressState& progress, const ItemDatabase& items);

struct Purchase {
    bool bought = false;
    std::string message; // empty when the row sells nothing
};
// Buys whatever shop row `row` sells, if it can be afforded.
Purchase buy(int row, ProgressState& progress, const ItemDatabase& items);
// The fur shown on cosmetics row `row` (null for "Default fur" and "Back").
const CosmeticDef* cosmeticAtRow(int row, const ProgressState& progress, const ItemDatabase& items);
// Equips the fur on cosmetics row `row`. False if the row is not a fur.
bool equipCosmeticRow(int row, ProgressState& progress, const ItemDatabase& items);

} // namespace pp::screens
