#include "ui/screens/InventoryScreen.hpp"

#include "core/Camera.hpp"
#include "ui/screens/MapScreen.hpp"
#include "ui/screens/ScreenText.hpp"

#include <algorithm>

namespace pp::screens {

namespace {
constexpr float kW = 640.f, kH = 360.f;
constexpr TabbedLayout kLayout{{12.f, 10.f, 64.f, 20.f},  42.f, 100.f, 8.f,
                               {40.f, 72.f, 376.f, 22.f}, 24.f, 7};

constexpr SDL_Color kInk{60, 45, 35, 255};
constexpr SDL_Color kPaper{245, 235, 210, 255};
constexpr SDL_Color kGold{250, 205, 80, 255};
constexpr TabbedColors kColors{kInk, kPaper, {205, 195, 172, 255}, kGold, {215, 155, 60, 255}};

const char* tabName(InvTab tab) {
    constexpr const char* kNames[] = {"Melee", "Ranged", "Magic", "Skins", "Items"};
    return kNames[static_cast<std::size_t>(tab)];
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
        for (const WeaponDef* w : d.weapons.inSlot(slot))
            if (p.abilities().has(w->ability))
                out.push_back({w->id, w->name, w == equipped ? "EQUIPPED" : ""});
        break;
    }
    case InvTab::Skins: {
        const std::string& worn = p.equippedCosmetic();
        out.push_back({"", "Default fur", worn.empty() ? "EQUIPPED" : ""});
        for (const CosmeticDef& c : d.items.cosmetics())
            if (p.ownsCosmetic(c.id))
                out.push_back({c.id, c.name, worn == c.id ? "EQUIPPED" : ""});
        break;
    }
    case InvTab::Items: // the map is owned from the start
        out.push_back({kAdventureMapId, mapTitle(d.worlds, p), "OPEN"});
        if (p.abilities().has("doubleJump"))
            out.push_back({"doubleJump", "Jump boots", "OWNED"});
        if (p.heartCount() > 0)
            out.push_back({"hearts", "Heart containers", "+" + std::to_string(p.heartCount())});
        for (const RelicDef& relic : d.items.relics())
            if (p.ownsRelic(relic.id))
                out.push_back({relic.id, relic.name, "FOUND"});
        break;
    }
    return out;
}

std::vector<InvTab> inventoryTabs(const InventoryData& data) {
    std::vector<InvTab> tabs;
    for (const InvTab tab :
         {InvTab::Melee, InvTab::Ranged, InvTab::Magic, InvTab::Skins, InvTab::Items})
        if (!inventoryEntries(tab, data).empty())
            tabs.push_back(tab);
    return tabs;
}

bool allContentUnlocked(const InventoryData& d) {
    const ProgressState& p = d.progress;
    for (const WeaponSlot slot : {WeaponSlot::Melee, WeaponSlot::Ranged, WeaponSlot::Magic})
        for (const WeaponDef* w : d.weapons.inSlot(slot))
            if (!p.abilities().has(w->ability))
                return false;
    for (const CosmeticDef& c : d.items.cosmetics())
        if (!p.ownsCosmetic(c.id))
            return false;
    for (const RelicDef& relic : d.items.relics())
        if (!p.ownsRelic(relic.id))
            return false;
    return p.abilities().has("doubleJump");
}

std::vector<MenuItem> inventoryMenu(InvTab tab, const InventoryData& data) {
    std::vector<MenuItem> items;
    for (const InvEntry& e : inventoryEntries(tab, data)) items.push_back({e.name, e.status, true});
    items.push_back({"Back", "", true});
    for (const InvTab t : inventoryTabs(data))
        items.push_back({tabName(t), "", true});
    return items;
}

std::vector<SDL_FRect> inventoryHitRects(int entryCount, int selected, int tabCount) {
    return tabbedHitRects(kLayout, entryCount, selected, tabCount);
}

bool equipEntry(InvTab tab, const InvEntry& entry, ProgressState& progress,
                const WeaponCatalog& weapons) {
    if (tab == InvTab::Items)
        return false;
    if (tab == InvTab::Skins) {
        if (!entry.id.empty() && !progress.ownsCosmetic(entry.id))
            return false;
        progress.equipCosmetic(entry.id);
        return true;
    }
    const WeaponDef* w = weapons.find(entry.id);
    return w && progress.equipWeapon(*w);
}

std::vector<std::string> inventoryDetail(InvTab tab, int row, const InventoryData& d,
                                         const InputManager& input) {
    const auto entries = inventoryEntries(tab, d);
    if (row < 0 || row >= static_cast<int>(entries.size())) return {};
    const InvEntry& e = entries[static_cast<std::size_t>(row)];
    switch (tab) {
    case InvTab::Skins:
        return {"Enter or click to wear it."};
    case InvTab::Items:
        if (e.id == kAdventureMapId)
            return {"A torn chart of the HUB and its islands.", "Enter or click to unfold it."};
        if (e.id == "hearts")
            return {"Each one permanently adds 1 max health.",
                    "Max health: " + std::to_string(d.baseMaxHealth + d.progress.heartCount())};
        if (e.id == "doubleJump") return abilityDetail(input, e.id);
        for (const RelicDef& relic : d.items.relics())
            if (relic.id == e.id) return {relic.description};
        return {};
    default:
        return abilityDetail(input, abilityFor(tab));
    }
}

void drawInventory(Renderer& r, InvTab tab, const InventoryData& data, const MenuList& menu,
                   const InventoryLook& look) {
    const Camera screen{kW, kH};
    const auto entries = inventoryEntries(tab, data);
    const auto tabs = inventoryTabs(data);
    const int count = static_cast<int>(entries.size());
    const auto rects = inventoryHitRects(count, menu.selected(), static_cast<int>(tabs.size()));

    static const UiTheme kPlain{};
    const UiTheme& t = look.theme ? *look.theme : kPlain;
    const SDL_Color ink = look.theme ? t.text : kInk;
    const SDL_Color paper = look.theme ? t.paper : kPaper;
    const SDL_Color gold = look.theme ? t.selected : kGold;
    const TabbedColors colors = look.theme ? TabbedColors{t.text, t.paper, {232, 208, 170, 255},
                                                          t.selected, t.pressed}
                                           : kColors;

    r.fillRect({0.f, 0.f, kW, kH}, t.background, screen);
    if (t.page) { // the place's backdrop, with cards so the text stays readable over it
        r.drawImage(t.page, {0.f, 0.f, kW, kH});
        drawSheet(r, {136.f, 8.f, 368.f, 58.f}, t);
        if (count > 0) {
            const int shown = std::min(count, kLayout.visibleRows);
            drawSheet(r, {32.f, 68.f, 392.f, static_cast<float>(shown) * kLayout.rowStep + 6.f}, t);
        }
        const float width = static_cast<float>(look.footer.size() * 8) + 24.f;
        drawSheet(r, {(kW - width) * 0.5f, 336.f, width, 20.f}, t);
    }
    drawCentered(r, kW * 0.5f, 16.f, "INVENTORY", look.theme ? t.title : kInk);

    std::vector<std::string> names;
    int open = 0;
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        names.push_back(tabName(tabs[i]));
        if (tabs[i] == tab)
            open = static_cast<int>(i);
    }
    drawTabBar(r, rects, count, names, open, menu.selected(), look.pressed, colors);

    for (int i = 0; i < count; ++i) {
        const SDL_FRect& a = rects[static_cast<std::size_t>(i)];
        if (a.w <= 0.f) continue; // scrolled away
        const InvEntry& e = entries[static_cast<std::size_t>(i)];
        const SDL_Color fill = menu.selected() != i ? paper
                               : look.pressed == i  ? colors.pressed
                                                    : gold;
        drawBox(r, a, ink, fill);
        r.drawDebugText(a.x + 10.f, a.y + 7.f, e.name, ink);
        r.drawDebugText(a.x + a.w - 10.f - static_cast<float>(e.status.size() * 8), a.y + 7.f,
                        e.status, ink);
    }

    drawBox(r, kInventoryPreview, ink, paper);
    if (allContentUnlocked(data)) {
        const SDL_FRect banner{kInventoryPreview.x, 212.f, kInventoryPreview.w, 36.f};
        drawBox(r, banner, ink, gold);
        drawCentered(r, banner.x + banner.w * 0.5f, banner.y + 8.f, "All content", ink);
        drawCentered(r, banner.x + banner.w * 0.5f, banner.y + 20.f, "unlocked!", ink);
    }

    if (!look.detail.empty()) {
        const float h = static_cast<float>(look.detail.size()) * 12.f + 12.f;
        drawBox(r, {40.f, 244.f, 376.f, h}, ink, paper);
        for (std::size_t i = 0; i < look.detail.size(); ++i)
            r.drawDebugText(50.f, 251.f + static_cast<float>(i) * 12.f, look.detail[i], ink);
    }
    drawCentered(r, kW * 0.5f, 342.f, look.footer, ink);
}

} // namespace pp::screens
