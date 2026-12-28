#include "ui/screens/ShopScreen.hpp"

#include "gameplay/AbilityPickup.hpp"
#include "ui/screens/ScreenText.hpp"

namespace pp::screens {

namespace {
constexpr TabbedLayout kLayout{{112.f, 22.f, 56.f, 18.f},  44.f, 80.f, 4.f,
                               {110.f, 74.f, 280.f, 24.f}, 26.f, 5};
constexpr const char* kSectionNames[kShopSections] = {"Skins", "Melee", "Range", "Magic", "Items"};
constexpr SDL_FRect kDetail{112.f, 214.f, 416.f, 108.f};

const UpgradeDef* upgradeById(const ItemDatabase& items, const std::string& id) {
    for (const UpgradeDef& u : items.upgrades())
        if (u.id == id)
            return &u;
    return nullptr;
}

const char* weaponIcon(ShopSection section) {
    return section == ShopSection::Melee ? "sword" : "boomerang";
}

std::string levelText(const ShopEntry& e) {
    return "Lv " + std::to_string(e.level) + "/" + std::to_string(e.maxLevel);
}
} // namespace

std::vector<ShopEntry> shopEntries(ShopSection section, const ProgressState& progress,
                                   const ItemDatabase& items) {
    std::vector<ShopEntry> out;
    const auto priced = [&](ShopEntry& e, int cost) {
        e.cost = cost;
        e.state = progress.coins() >= cost ? ShopState::Available : ShopState::Unaffordable;
    };
    if (section == ShopSection::Skins) {
        const std::string& worn = progress.equippedCosmetic();
        out.push_back({ShopEntry::Kind::Skin, "", "Default fur", "The panda's own coat.",
                       worn.empty() ? ShopState::Equipped : ShopState::Owned});
        for (const CosmeticDef& c : items.cosmetics()) {
            ShopEntry e{ShopEntry::Kind::Skin, c.id, c.name,
                        "A new coat for the panda. It only changes looks."};
            if (worn == c.id)
                e.state = ShopState::Equipped;
            else if (progress.ownsCosmetic(c.id))
                e.state = ShopState::Owned;
            else
                priced(e, c.price);
            out.push_back(e);
        }
    } else if (section == ShopSection::Melee || section == ShopSection::Range) {
        const auto wanted = section == ShopSection::Melee ? UpgradeDef::Effect::SwordDamage
                                                          : UpgradeDef::Effect::BoomerangDamage;
        for (const UpgradeDef& u : items.upgrades()) {
            if (u.effect != wanted)
                continue;
            ShopEntry e{ShopEntry::Kind::Upgrade, u.id, u.name, u.description};
            e.level = progress.upgradeLevel(u.id);
            e.maxLevel = static_cast<int>(u.prices.size());
            if (e.level < e.maxLevel)
                priced(e, u.prices[static_cast<std::size_t>(e.level)]);
            out.push_back(e);
        }
    }
    return out;
}

std::string shopStateName(ShopState state) {
    switch (state) {
    case ShopState::Equipped:
        return "EQUIPPED";
    case ShopState::Owned:
        return "OWNED";
    case ShopState::Available:
        return "AVAILABLE";
    case ShopState::Unaffordable:
        return "NOT ENOUGH COINS";
    }
    return {};
}

std::vector<MenuItem> shopMenu(ShopSection section, const ProgressState& progress,
                               const ItemDatabase& items) {
    std::vector<MenuItem> rows;
    for (const ShopEntry& e : shopEntries(section, progress, items)) {
        std::string status = e.cost > 0 ? std::to_string(e.cost) + "c" : shopStateName(e.state);
        if (e.kind == ShopEntry::Kind::Upgrade)
            status = levelText(e) + " " + status;
        rows.push_back({e.name, status, true});
    }
    rows.push_back({"Back", "", true});
    for (const char* name : kSectionNames)
        rows.push_back({name, "", true});
    return rows;
}

std::vector<SDL_FRect> shopHitRects(int entryCount, int selected) {
    return tabbedHitRects(kLayout, entryCount, selected, kShopSections);
}

std::vector<std::string> shopDetail(ShopSection section, int row, const ProgressState& progress,
                                    const ItemDatabase& items) {
    std::vector<std::string> out;
    const auto entries = shopEntries(section, progress, items);
    if (row >= 0 && row < static_cast<int>(entries.size())) {
        const ShopEntry& e = entries[static_cast<std::size_t>(row)];
        out.push_back(e.name);
        for (const std::string& line : wrapText(e.description, 50))
            out.push_back(line);
        if (e.kind == ShopEntry::Kind::Upgrade)
            out.push_back("Level " + std::to_string(e.level) + " of " + std::to_string(e.maxLevel));
        if (e.cost > 0)
            out.push_back("Cost: " + std::to_string(e.cost) + " coins");
        out.push_back("Status: " + shopStateName(e.state));
        if (e.kind == ShopEntry::Kind::Skin && e.state == ShopState::Owned)
            out.push_back("Wear it from your Inventory.");
    }
    out.push_back("You have " + std::to_string(progress.coins()) + " coins.");
    return out;
}

Purchase buy(const ShopEntry& entry, ProgressState& progress, const ItemDatabase& items) {
    if (entry.kind == ShopEntry::Kind::Upgrade) {
        const UpgradeDef* u = upgradeById(items, entry.id);
        if (!u)
            return {};
        const int level = progress.upgradeLevel(u->id);
        if (level >= static_cast<int>(u->prices.size()))
            return {false, "Already fully upgraded"};
        if (!progress.spendCoins(u->prices[static_cast<std::size_t>(level)]))
            return {false, "Not enough coins"};
        progress.setUpgradeLevel(u->id, level + 1);
        return {true, u->name + " upgraded!"};
    }
    const CosmeticDef* c = items.cosmetic(entry.id);
    if (!c || progress.ownsCosmetic(c->id)) // the default fur is always yours
        return {false, "You already own that"};
    if (!progress.spendCoins(c->price))
        return {false, "Not enough coins"};
    progress.addCosmetic(c->id);
    return {true, c->name + " unlocked - wear it from Inventory"};
}

void drawShop(Renderer& r, ShopSection section, const ProgressState& progress,
              const ItemDatabase& items, const MenuList& menu, const ShopLook& look) {
    const Camera screen{640.f, 360.f};
    const UiTheme& t = look.theme;
    const auto entries = shopEntries(section, progress, items);
    const auto rows = shopMenu(section, progress, items);
    const int count = static_cast<int>(entries.size());
    const int selected = menu.selected();
    const auto rects = shopHitRects(count, selected);
    const auto fill = [&](int row) {
        if (selected != row)
            return t.paper;
        return look.pressed == row ? t.pressed : t.selected;
    };

    r.fillRect({0.f, 0.f, 640.f, 360.f}, t.background, screen);
    r.drawImage(t.page, {0.f, 0.f, 640.f, 360.f});
    drawSheet(r, {104.f, 18.f, 432.f, 334.f}, t);
    drawCentered(r, 320.f, 27.f, "ITEM SHOP", t.title);

    const std::vector<std::string> names(std::begin(kSectionNames), std::end(kSectionNames));
    drawTabBar(r, rects, count, names, static_cast<int>(section), selected, look.pressed,
               {t.text, t.paper, {232, 208, 170, 255}, t.selected, t.pressed});

    if (entries.empty())
        drawCentered(r, 250.f, 130.f, "Nothing sold here yet.", t.text);
    for (int i = 0; i < count; ++i) {
        const SDL_FRect& a = rects[static_cast<std::size_t>(i)];
        if (a.w <= 0.f)
            continue; // scrolled away
        const ShopEntry& e = entries[static_cast<std::size_t>(i)];
        const std::string& status = rows[static_cast<std::size_t>(i)].status;
        drawBox(r, a, t.frame, fill(i));
        if (e.kind == ShopEntry::Kind::Skin) { // a swatch of the fur
            const CosmeticDef* c = items.cosmetic(e.id);
            drawBox(r, {a.x + 6.f, a.y + 5.f, 14.f, 14.f}, t.frame,
                    c ? c->tint : SDL_Color{255, 255, 255, 255});
        } else {
            drawAbilityIcon(r, screen, weaponIcon(section), {a.x + 13.f, a.y + 12.f}, look.time,
                            0.65f);
        }
        const SDL_Color ink = e.state == ShopState::Unaffordable ? t.dimText : t.text;
        r.drawDebugText(a.x + 28.f, a.y + 8.f, e.name, t.text);
        r.drawDebugText(a.x + a.w - 8.f - static_cast<float>(status.size() * 8), a.y + 8.f, status,
                        ink);
    }

    // The preview: the panda for skins (drawn by the caller), else the weapon being improved.
    drawBox(r, kShopPreview, t.frame, t.paper);
    const float cx = kShopPreview.x + kShopPreview.w * 0.5f;
    if (selected < count) {
        const ShopEntry& e = entries[static_cast<std::size_t>(selected)];
        if (e.kind == ShopEntry::Kind::Upgrade) {
            drawAbilityIcon(r, screen, weaponIcon(section), {cx, kShopPreview.y + 55.f}, look.time,
                            2.f);
            drawCentered(r, cx, kShopPreview.y + 112.f, levelText(e), t.text);
        } else {
            const std::string badge =
                e.cost > 0 ? std::to_string(e.cost) + " coins" : shopStateName(e.state);
            drawCentered(r, cx, kShopPreview.y + 112.f, badge, t.text);
        }
    }

    drawBox(r, kDetail, t.frame, t.paper);
    const auto detail = shopDetail(section, selected, progress, items);
    for (std::size_t i = 0; i < detail.size(); ++i)
        r.drawDebugText(kDetail.x + 8.f, kDetail.y + 7.f + static_cast<float>(i) * 12.f, detail[i],
                        t.text);
    drawCentered(r, 320.f, 334.f, look.footer, t.text);
}

} // namespace pp::screens
