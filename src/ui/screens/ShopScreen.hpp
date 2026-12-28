#pragma once
#include "progress/Items.hpp"
#include "progress/ProgressState.hpp"
#include "render/Renderer.hpp"
#include "ui/Menu.hpp"
#include "ui/screens/TabbedList.hpp"

#include <optional>
#include <string>
#include <vector>

// The Item Shop: what it lists, what its rows do and how it looks.
// No window, sound or saving here; Game does those.
namespace pp::screens {

enum class ShopSection { Skins, Melee, Range, Magic, Items };
inline constexpr int kShopSections = 5;

enum class ShopState { Equipped, Owned, Available, Unaffordable };

struct ShopEntry {
    enum class Kind { Skin, Upgrade };
    Kind kind = Kind::Skin;
    std::string id; // cosmetic or upgrade id ("" = default fur)
    std::string name;
    std::string description;
    ShopState state = ShopState::Owned;
    int cost = 0;                // of the next purchase; 0 once owned
    int level = 0, maxLevel = 0; // upgrades only
};

// Upgrades are filed under the weapon they improve. Sections with nothing to sell are empty.
std::vector<ShopEntry> shopEntries(ShopSection section, const ProgressState& progress,
                                   const ItemDatabase& items);
// The open section's entries, then Back, then one row per section.
std::vector<MenuItem> shopMenu(ShopSection section, const ProgressState& progress,
                               const ItemDatabase& items);
std::vector<SDL_FRect> shopHitRects(int entryCount, int selected);
std::string shopStateName(ShopState state);
// What the box under the list says about a row (any row past the entries: just the coins).
std::vector<std::string> shopDetail(ShopSection section, int row, const ProgressState& progress,
                                    const ItemDatabase& items);

struct Purchase {
    bool bought = false;
    std::string message;
};
// Buys the next level or the skin, if it can be afforded.
Purchase buy(const ShopEntry& entry, ProgressState& progress, const ItemDatabase& items);

struct ShopLook {
    std::optional<int> pressed; // held down by the mouse button
    std::string footer;
    const UiTheme& theme;
    float time = 0.f; // for the icons' glow
};

// The skin preview is drawn on top by the caller, inside kShopPreview.
inline constexpr SDL_FRect kShopPreview{396.f, 74.f, 132.f, 130.f};
void drawShop(Renderer& r, ShopSection section, const ProgressState& progress,
              const ItemDatabase& items, const MenuList& menu, const ShopLook& look);

} // namespace pp::screens
