#pragma once
// The Adventure Map: a torn parchment with the HUB in the middle and a piece for each island
// around it. The rows stay a MenuList (island index, then Back); only their places on screen
// differ from a list. Which pieces show is read from ProgressState, so nothing new is saved.
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "ui/Menu.hpp"
#include "ui/UiTheme.hpp"
#include "world/WorldDatabase.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

// The map's 3x3 grid on the 640x360 screen. tools/make_map_art.py draws to the same sizes.
inline constexpr float kMapCellW = 152.f, kMapCellH = 88.f, kMapArtPad = 8.f;
inline constexpr SDL_FPoint kMapOrigin{92.f, 32.f};
// The inventory item that opens the map.
inline constexpr const char* kAdventureMapId = "adventureMap";

enum class IslandState {
    Missing,  // torn away
    Sketched, // open to visit, but its piece hasn't been found: a pencil outline
    Restored  // its piece is found
};
IslandState islandState(const WorldDatabase& db, const ProgressState& progress, std::size_t island);
// "Adventure Map - (n/8 Pieces Found)"
std::string mapTitle(const WorldDatabase& db, const ProgressState& progress);

// The cell an island's piece fills.
SDL_FRect mapCellRect(const WorldDef& world);
// One click area per island, then one for Back: the same order as mapItems().
std::vector<SDL_FRect> mapHitRects(const WorldDatabase& db);
std::vector<MenuItem> mapItems(const WorldDatabase& db, const ProgressState& progress);

// The pieces, loaded once. Throws if an image is missing.
class MapArt {
  public:
    struct Piece {
        Texture face, edge, sketch; // the HUB piece has no sketch
    };
    MapArt(Renderer& renderer, const std::filesystem::path& dir, const WorldDatabase& db);
    const Piece& hub() const {
        return hub_;
    }
    const Piece& island(std::size_t i) const {
        return islands_.at(i);
    }

  private:
    Piece hub_;
    std::vector<Piece> islands_;
};

// A piece sliding back into the map.
struct MapReveal {
    std::vector<std::size_t> islands; // which ones are arriving
    float progress = 1.f;             // 0 -> 1
};

// The map as it stands, with its grid's top left corner at `origin`.
void drawWorldMap(Renderer& r, const MapArt& art, const WorldDatabase& db,
                  const ProgressState& progress, SDL_FPoint origin, float scale,
                  const MapReveal& reveal = {});

struct MapLook {
    std::optional<int> pressed; // held down by the mouse button
    std::string footer;
    const UiTheme& theme; // the port from the boat, the town from the inventory
    std::string backHint; // where Back leads
    MapReveal reveal;
};

void drawMap(Renderer& r, const MapArt& art, const WorldDatabase& db, const ProgressState& progress,
             const MenuList& menu, const MapLook& look);

} // namespace pp::screens
