#pragma once
// The adventure map the boat opens: eight islands, the sea route between them and the map
// pieces found so far. The rows stay a MenuList (island index, then Back); only their places
// on screen differ from a list.
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "ui/Menu.hpp"
#include "world/WorldDatabase.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

// Where each island is drawn (640x360), in world order.
std::vector<SDL_FPoint> mapPositions(const WorldDatabase& db);
// One click area per island, then one for Back: the same order as mapItems().
std::vector<SDL_FRect> mapHitRects(const WorldDatabase& db);
std::vector<MenuItem> mapItems(const WorldDatabase& db, const ProgressState& progress);

struct MapLook {
    std::optional<int> pressed; // held down by the mouse button
    std::string footer;
};

void drawMap(Renderer& r, const WorldDatabase& db, const ProgressState& progress,
             const MenuList& menu, const MapLook& look);

} // namespace pp::screens
