#include "ui/screens/InventoryScreens.hpp"

#include "ui/screens/ScreenText.hpp"

namespace pp::screens {

const CosmeticDef* cosmeticAtRow(int row, const ProgressState& progress, const ItemDatabase& items) {
    int index = 0; // row 0 is "Default fur"
    for (const CosmeticDef& c : items.cosmetics()) {
        if (!progress.ownsCosmetic(c.id))
            continue;
        if (++index == row)
            return &c;
    }
    return nullptr;
}

std::vector<MenuItem> inventoryItems(const ProgressState& progress, const ItemDatabase& items) {
    const Abilities& ab = progress.abilities();
    const auto owned = [](bool b) { return std::string(b ? "OWNED" : "LOCKED"); };
    return {{"Sword", owned(ab.sword), true},
            {"Jump boots", owned(ab.doubleJump), true},
            {"Boomerang", owned(ab.boomerang), true},
            {"Heart containers", "+" + std::to_string(progress.heartCount()), true},
            {"Relics", std::to_string(progress.relics().size()) + "/" + std::to_string(items.relics().size()), true},
            {"Cosmetics", "", true},
            {"Coin shop", std::to_string(progress.coins()) + "c", true},
            {"Back", "", true}};
}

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

std::vector<MenuItem> cosmeticItems(const ProgressState& progress, const ItemDatabase& items) {
    std::vector<MenuItem> rows;
    rows.push_back({"Default fur", progress.equippedCosmetic().empty() ? "EQUIPPED" : "", true});
    for (const CosmeticDef& c : items.cosmetics()) {
        if (!progress.ownsCosmetic(c.id))
            continue;
        rows.push_back({c.name, progress.equippedCosmetic() == c.id ? "EQUIPPED" : "", true});
    }
    rows.push_back({"Back", "", true});
    return rows;
}

std::vector<std::string> inventoryDetail(int row, const ProgressState& progress, const ItemDatabase& items,
                                         const InputManager& input, int baseMaxHealth) {
    static const char* const kAbilityIds[] = {"sword", "doubleJump", "boomerang"};
    if (row >= kInvSword && row <= kInvBoomerang) {
        if (progress.abilities().has(kAbilityIds[row]))
            return abilityDetail(input, kAbilityIds[row]);
        return {"Not found yet. Explore the levels to find it."};
    }
    switch (row) {
    case kInvHearts:
        return {"Heart containers found: " + std::to_string(progress.heartCount()) + ".",
                "Each one permanently adds 1 max health.",
                "Max health: " + std::to_string(baseMaxHealth + progress.heartCount())};
    case kInvRelics: {
        if (progress.relics().empty())
            return {"No relics yet. They hide in secret places."};
        std::vector<std::string> out;
        for (const RelicDef& r : items.relics())
            if (progress.ownsRelic(r.id))
                out.push_back(r.name + ": " + r.description);
        return out;
    }
    case kInvCosmetics:
        return {"Change the color of your fur."};
    case kInvShop:
        return {"Spend coins on upgrades and cosmetics."};
    default:
        return {};
    }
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
        return {true, c.name + " unlocked - equip it in Cosmetics"};
    }
    return {}; // the Back row
}

bool equipCosmeticRow(int row, ProgressState& progress, const ItemDatabase& items) {
    if (row == 0) {
        progress.equipCosmetic("");
        return true;
    }
    const CosmeticDef* c = cosmeticAtRow(row, progress, items);
    if (!c)
        return false; // the Back row
    progress.equipCosmetic(c->id);
    return true;
}

} // namespace pp::screens
