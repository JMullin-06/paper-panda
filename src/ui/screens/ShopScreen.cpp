#include "ui/screens/ShopScreen.hpp"

#include "ui/screens/ScreenText.hpp"

namespace pp::screens {

std::vector<MenuItem> shopItems(const ProgressState& progress, const ItemDatabase& items) {
    std::vector<MenuItem> rows;
    for (const UpgradeDef& u : items.upgrades()) {
        const int level = progress.upgradeLevel(u.id);
        const int max = static_cast<int>(u.prices.size());
        rows.push_back({u.name + "  " + std::to_string(level) + "/" + std::to_string(max),
                        level >= max ? std::string("MAX")
                                     : std::to_string(u.prices[static_cast<std::size_t>(level)]) + "c",
                        true});
    }
    for (const CosmeticDef& c : items.cosmetics()) {
        rows.push_back(
            {c.name, progress.ownsCosmetic(c.id) ? std::string("OWNED") : std::to_string(c.price) + "c", true});
    }
    rows.push_back({"Back", "", true});
    return rows;
}

std::vector<std::string> shopDetail(int row, const ProgressState& progress, const ItemDatabase& items) {
    std::vector<std::string> out;
    const int upgrades = static_cast<int>(items.upgrades().size());
    const int cosmetics = static_cast<int>(items.cosmetics().size());
    if (row >= 0 && row < upgrades) {
        const UpgradeDef& u = items.upgrades()[static_cast<std::size_t>(row)];
        const int level = progress.upgradeLevel(u.id);
        out.push_back(u.description);
        if (level < static_cast<int>(u.prices.size()))
            out.push_back("Next level costs " + std::to_string(u.prices[static_cast<std::size_t>(level)]) +
                          " coins.");
        else
            out.push_back("Fully upgraded.");
    } else if (row >= 0 && row - upgrades < cosmetics) {
        const CosmeticDef& c = items.cosmetics()[static_cast<std::size_t>(row - upgrades)];
        out.push_back(progress.ownsCosmetic(c.id) ? c.name + " is yours."
                                                  : c.name + " costs " + std::to_string(c.price) + " coins.");
    }
    out.push_back("You have " + std::to_string(progress.coins()) + " coins.");
    return out;
}

Purchase buy(int row, ProgressState& progress, const ItemDatabase& items) {
    const int upgrades = static_cast<int>(items.upgrades().size());
    if (row >= 0 && row < upgrades) {
        const UpgradeDef& u = items.upgrades()[static_cast<std::size_t>(row)];
        const int level = progress.upgradeLevel(u.id);
        if (level >= static_cast<int>(u.prices.size()))
            return {false, "Already fully upgraded"};
        if (!progress.spendCoins(u.prices[static_cast<std::size_t>(level)]))
            return {false, "Not enough coins"};
        progress.setUpgradeLevel(u.id, level + 1);
        return {true, u.name + " upgraded!"};
    }
    if (row >= upgrades && row - upgrades < static_cast<int>(items.cosmetics().size())) {
        const CosmeticDef& c = items.cosmetics()[static_cast<std::size_t>(row - upgrades)];
        if (progress.ownsCosmetic(c.id))
            return {false, "You already own that"};
        if (!progress.spendCoins(c.price))
            return {false, "Not enough coins"};
        progress.addCosmetic(c.id);
        return {true, c.name + " unlocked - wear it from Inventory"};
    }
    return {}; // the Back row
}

} // namespace pp::screens
