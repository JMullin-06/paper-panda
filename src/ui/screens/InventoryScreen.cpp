#include "ui/screens/InventoryScreen.hpp"

#include "core/Camera.hpp"
#include "ui/screens/ScreenText.hpp"

#include <algorithm>

namespace pp::screens {

namespace {
constexpr float kW = 640.f, kH = 360.f;
constexpr int kVisibleRows = 7;
constexpr const char* kTabNames[kInvTabs] = {"Melee", "Ranged", "Magic", "Skins", "Keepsakes"};
constexpr SDL_FRect kBack{12.f, 10.f, 64.f, 20.f};

constexpr SDL_Color kInk{60, 45, 35, 255};
constexpr SDL_Color kPaper{245, 235, 210, 255};
constexpr SDL_Color kDim{140, 130, 120, 255};
constexpr SDL_Color kGold{250, 205, 80, 255};
constexpr SDL_Color kGoldDown{215, 155, 60, 255};

SDL_FRect tabRect(int i) {
    return {54.f + static_cast<float>(i) * 108.f, 42.f, 100.f, 20.f};
}

void box(Renderer& r, const Camera& cam, const SDL_FRect& a, SDL_Color fill) {
    r.fillRect(a, kInk, cam);
    r.fillRect({a.x + 2.f, a.y + 2.f, a.w - 4.f, a.h - 4.f}, fill, cam);
}

void text(Renderer& r, float centerX, float y, const std::string& s, SDL_Color color = kInk) {
    r.drawDebugText(centerX - static_cast<float>(s.size() * 8) * 0.5f, y, s, color);
}

const char* abilityFor(InvTab tab) {
    return tab == InvTab::Melee ? "sword" : tab == InvTab::Ranged ? "boomerang" : "";
}
} // namespace

std::vector<InvEntry> inventoryEntries(InvTab tab, const InventoryData& d) {
    std::vector<InvEntry> out;
    const ProgressState& p = d.progress;
    switch (tab) {
    case InvTab::Melee:
    case InvTab::Ranged:
    case InvTab::Magic: {
        const auto slot = static_cast<WeaponSlot>(tab);
        const WeaponDef* equipped =
            d.weapons.resolve(slot, p.equippedWeapons()[static_cast<std::size_t>(slot)]);
        for (const WeaponDef* w : d.weapons.inSlot(slot)) {
            const bool owned = p.abilities().has(w->ability);
            out.push_back({w->id, w->name, !owned ? "LOCKED" : w == equipped ? "EQUIPPED" : "", owned});
        }
        break;
    }
    case InvTab::Skins: {
        const std::string& worn = p.equippedCosmetic();
        out.push_back({"", "Default fur", worn.empty() ? "EQUIPPED" : "", true});
        for (const CosmeticDef& c : d.items.cosmetics()) {
            const bool owned = p.ownsCosmetic(c.id);
            out.push_back({c.id, c.name, !owned ? "LOCKED" : worn == c.id ? "EQUIPPED" : "", owned});
        }
        break;
    }
    case InvTab::Keepsakes: {
        const bool boots = p.abilities().has("doubleJump");
        out.push_back({"doubleJump", "Jump boots", boots ? "OWNED" : "LOCKED", boots});
        out.push_back({"hearts", "Heart containers", "+" + std::to_string(p.heartCount()), true});
        for (const RelicDef& relic : d.items.relics()) {
            const bool owned = p.ownsRelic(relic.id);
            out.push_back({relic.id, owned ? relic.name : "Unknown relic", owned ? "FOUND" : "", owned});
        }
        break;
    }
    }
    return out;
}

std::vector<MenuItem> inventoryMenu(InvTab tab, const InventoryData& data) {
    std::vector<MenuItem> items;
    for (const InvEntry& e : inventoryEntries(tab, data)) items.push_back({e.name, e.status, true});
    items.push_back({"Back", "", true});
    for (const char* name : kTabNames) items.push_back({name, "", true});
    return items;
}

std::vector<SDL_FRect> inventoryHitRects(int entryCount, int selected) {
    const int anchor = selected < entryCount ? selected : 0;
    const int first = std::max(0, anchor - kVisibleRows + 1);
    std::vector<SDL_FRect> rects;
    for (int i = 0; i < entryCount; ++i) {
        const bool shown = i >= first && i < first + kVisibleRows;
        rects.push_back(shown ? SDL_FRect{40.f, 72.f + static_cast<float>(i - first) * 24.f, 376.f, 22.f}
                              : SDL_FRect{0.f, 0.f, 0.f, 0.f});
    }
    rects.push_back(kBack);
    for (int i = 0; i < kInvTabs; ++i) rects.push_back(tabRect(i));
    return rects;
}

int stepInventoryRow(int selected, int delta, int entryCount) {
    const int rows = entryCount + 1; // the entries and Back
    if (selected >= rows) return delta > 0 ? 0 : entryCount; // from a tab
    return ((selected + delta) % rows + rows) % rows;
}

bool equipEntry(InvTab tab, const InvEntry& entry, ProgressState& progress,
                const WeaponCatalog& weapons) {
    if (!entry.owned || tab == InvTab::Keepsakes) return false;
    if (tab == InvTab::Skins) {
        progress.equipCosmetic(entry.id);
        return true;
    }
    const WeaponDef* w = weapons.find(entry.id);
    return w && progress.equipWeapon(*w);
}

std::vector<std::string> inventoryDetail(InvTab tab, int row, const InventoryData& d,
                                         const InputManager& input) {
    const auto entries = inventoryEntries(tab, d);
    if (entries.empty()) return {"No magic found yet."};
    if (row < 0 || row >= static_cast<int>(entries.size())) return {};
    const InvEntry& e = entries[static_cast<std::size_t>(row)];
    switch (tab) {
    case InvTab::Skins:
        return {e.owned ? std::string("Enter or click to wear it.") : "Sold at the Item Shop."};
    case InvTab::Keepsakes:
        if (e.id == "hearts")
            return {"Each one permanently adds 1 max health.",
                    "Max health: " + std::to_string(d.baseMaxHealth + d.progress.heartCount())};
        if (!e.owned) return {"Not found yet. Explore the levels."};
        if (e.id == "doubleJump") return abilityDetail(input, e.id);
        for (const RelicDef& relic : d.items.relics())
            if (relic.id == e.id) return {relic.description};
        return {};
    default:
        if (!e.owned) return {"Not found yet. Explore the levels to find it."};
        return abilityDetail(input, abilityFor(tab));
    }
}

void drawInventory(Renderer& r, InvTab tab, const InventoryData& data, const MenuList& menu,
                   const InventoryLook& look) {
    const Camera screen{kW, kH};
    const auto entries = inventoryEntries(tab, data);
    const int count = static_cast<int>(entries.size());
    const auto rects = inventoryHitRects(count, menu.selected());
    const auto fill = [&](int row, SDL_Color idle) {
        if (menu.selected() != row) return idle;
        return look.pressed == row ? kGoldDown : kGold;
    };

    r.fillRect({0.f, 0.f, kW, kH}, {235, 225, 200, 255}, screen);
    text(r, kW * 0.5f, 16.f, "INVENTORY");
    box(r, screen, kBack, fill(count, kPaper));
    text(r, kBack.x + kBack.w * 0.5f, kBack.y + 6.f, "Back");

    for (int i = 0; i < kInvTabs; ++i) {
        const SDL_FRect a = tabRect(i);
        const bool open = i == static_cast<int>(tab);
        box(r, screen, a, fill(count + 1 + i, open ? kPaper : SDL_Color{205, 195, 172, 255}));
        if (open) r.fillRect({a.x + 8.f, a.y + a.h + 1.f, a.w - 16.f, 3.f}, kInk, screen);
        text(r, a.x + a.w * 0.5f, a.y + 6.f, kTabNames[i]);
    }

    for (int i = 0; i < count; ++i) {
        const SDL_FRect& a = rects[static_cast<std::size_t>(i)];
        if (a.w <= 0.f) continue; // scrolled away
        const InvEntry& e = entries[static_cast<std::size_t>(i)];
        const SDL_Color ink = e.owned ? kInk : kDim;
        box(r, screen, a, fill(i, kPaper));
        r.drawDebugText(a.x + 10.f, a.y + 7.f, e.name, ink);
        r.drawDebugText(a.x + a.w - 10.f - static_cast<float>(e.status.size() * 8), a.y + 7.f,
                        e.status, ink);
    }

    box(r, screen, kInventoryPreview, kPaper);

    if (!look.detail.empty()) {
        const float h = static_cast<float>(look.detail.size()) * 12.f + 12.f;
        box(r, screen, {40.f, 244.f, 376.f, h}, kPaper);
        for (std::size_t i = 0; i < look.detail.size(); ++i)
            r.drawDebugText(50.f, 251.f + static_cast<float>(i) * 12.f, look.detail[i], kInk);
    }
    text(r, kW * 0.5f, 342.f, look.footer);
}

} // namespace pp::screens
