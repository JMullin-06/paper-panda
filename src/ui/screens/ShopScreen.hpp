#pragma once
#include "progress/Items.hpp"
#include "progress/ProgressState.hpp"
#include "ui/Menu.hpp"

#include <string>
#include <vector>

// The Item Shop: what it lists and what its rows do.
// No window, sound or saving here; Game does those.
namespace pp::screens {

std::vector<MenuItem> shopItems(const ProgressState& progress, const ItemDatabase& items);

std::vector<std::string> shopDetail(int row, const ProgressState& progress, const ItemDatabase& items);

struct Purchase {
    bool bought = false;
    std::string message; // empty when the row sells nothing
};
// Buys whatever shop row `row` sells, if it can be afforded.
Purchase buy(int row, ProgressState& progress, const ItemDatabase& items);

} // namespace pp::screens
