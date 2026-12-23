#pragma once
#include "progress/ProgressState.hpp"
#include "ui/Menu.hpp"
#include "world/WorldDatabase.hpp"

#include <vector>

namespace pp {

// Rows of the island and level select screens. A row's index is the island index,
// or the level number minus one.
std::vector<MenuItem> worldSelectItems(const WorldDatabase& db, const ProgressState& progress);
std::vector<MenuItem> levelSelectItems(const WorldDef& world, const ProgressState& progress);

} // namespace pp
