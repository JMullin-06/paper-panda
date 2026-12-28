#include "ui/screens/MapScreen.hpp"

#include "core/Camera.hpp"
#include "ui/SelectMenus.hpp"
#include "ui/screens/TabbedList.hpp"

#include <algorithm>
#include <cmath>

namespace pp::screens {

namespace {
constexpr float kW = 640.f, kH = 360.f;
constexpr SDL_FRect kBack{12.f, 10.f, 64.f, 20.f};
constexpr float kHitInset = 3.f; // so neighbouring cells never share an edge

constexpr SDL_Color kInk{60, 45, 35, 255};
constexpr SDL_Color kPaper{245, 235, 210, 255};
constexpr SDL_Color kGold{250, 205, 80, 255};
constexpr SDL_Color kBoard{66, 48, 36, 255}; // the table showing through the torn parts

void padlock(Renderer& r, const Camera& cam, SDL_FPoint c, SDL_Color metal, SDL_Color hole) {
    r.fillRect({c.x - 5.f, c.y - 9.f, 10.f, 8.f}, metal, cam);
    r.fillRect({c.x - 3.f, c.y - 7.f, 6.f, 6.f}, hole, cam);
    r.fillRect({c.x - 7.f, c.y - 2.f, 14.f, 11.f}, metal, cam);
    r.fillRect({c.x - 1.f, c.y + 1.f, 2.f, 4.f}, hole, cam);
}

void frame(Renderer& r, const Camera& cam, const SDL_FRect& a, float thick, SDL_Color color) {
    r.fillRect({a.x, a.y, a.w, thick}, color, cam);
    r.fillRect({a.x, a.y + a.h - thick, a.w, thick}, color, cam);
    r.fillRect({a.x, a.y + thick, thick, a.h - thick * 2.f}, color, cam);
    r.fillRect({a.x + a.w - thick, a.y + thick, thick, a.h - thick * 2.f}, color, cam);
}

bool contains(const std::vector<std::size_t>& list, std::size_t value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}
} // namespace

IslandState islandState(const WorldDatabase& db, const ProgressState& progress, std::size_t island) {
    if (progress.ownsMapPiece(db.worlds().at(island).mapPiece)) return IslandState::Restored;
    return progress.worldUnlocked(db, island) ? IslandState::Sketched : IslandState::Missing;
}

std::string mapTitle(const WorldDatabase& db, const ProgressState& progress) {
    return "Adventure Map - (" + std::to_string(progress.mapPiecesFound(db)) + "/" +
           std::to_string(db.worlds().size()) + " Pieces Found)";
}

SDL_FRect mapCellRect(const WorldDef& world) {
    return {kMapOrigin.x + static_cast<float>(world.mapCol) * kMapCellW,
            kMapOrigin.y + static_cast<float>(world.mapRow) * kMapCellH, kMapCellW, kMapCellH};
}

std::vector<SDL_FRect> mapHitRects(const WorldDatabase& db) {
    std::vector<SDL_FRect> rects;
    for (const WorldDef& w : db.worlds()) {
        const SDL_FRect c = mapCellRect(w);
        rects.push_back(
            {c.x + kHitInset, c.y + kHitInset, c.w - kHitInset * 2.f, c.h - kHitInset * 2.f});
    }
    rects.push_back(kBack);
    return rects;
}

std::vector<MenuItem> mapItems(const WorldDatabase& db, const ProgressState& progress) {
    std::vector<MenuItem> items = worldSelectItems(db, progress);
    items.push_back({"Back", "", true});
    return items;
}

MapArt::MapArt(Renderer& renderer, const std::filesystem::path& dir, const WorldDatabase& db) {
    const auto load = [&](const std::string& name) {
        return renderer.loadImage((dir / (name + ".png")).string());
    };
    hub_.face = load("hub");
    hub_.edge = load("hub_edge");
    for (const WorldDef& w : db.worlds())
        islands_.push_back({load(w.id), load(w.id + "_edge"), load(w.id + "_sketch")});
}

void drawWorldMap(Renderer& r, const MapArt& art, const WorldDatabase& db,
                  const ProgressState& progress, SDL_FPoint origin, float scale,
                  const MapReveal& reveal) {
    const auto at = [&](int col, int row, SDL_FPoint shift) {
        return SDL_FRect{
            origin.x + (static_cast<float>(col) * kMapCellW - kMapArtPad + shift.x) * scale,
            origin.y + (static_cast<float>(row) * kMapCellH - kMapArtPad + shift.y) * scale,
            (kMapCellW + kMapArtPad * 2.f) * scale, (kMapCellH + kMapArtPad * 2.f) * scale};
    };
    const auto& worlds = db.worlds();
    const float t = std::clamp(reveal.progress, 0.f, 1.f);
    const auto arriving = [&](std::size_t i) { return t < 1.f && contains(reveal.islands, i); };
    const auto restored = [&](std::size_t i) {
        return islandState(db, progress, i) == IslandState::Restored;
    };

    for (std::size_t i = 0; i < worlds.size(); ++i) { // pencil first: torn rims lie over it
        if (islandState(db, progress, i) == IslandState::Sketched || arriving(i))
            r.drawImage(art.island(i).sketch, at(worlds[i].mapCol, worlds[i].mapRow, {}));
    }
    // Every rim, then every face: between two pieces the rims are hidden and the map is whole.
    r.drawImage(art.hub().edge, at(1, 1, {}));
    for (std::size_t i = 0; i < worlds.size(); ++i)
        if (restored(i) && !arriving(i))
            r.drawImage(art.island(i).edge, at(worlds[i].mapCol, worlds[i].mapRow, {}));
    r.drawImage(art.hub().face, at(1, 1, {}));
    for (std::size_t i = 0; i < worlds.size(); ++i)
        if (restored(i) && !arriving(i))
            r.drawImage(art.island(i).face, at(worlds[i].mapCol, worlds[i].mapRow, {}));

    // Arriving pieces drift in from outside and settle into place.
    const float left = (1.f - t) * (1.f - t);
    for (std::size_t i = 0; i < worlds.size(); ++i) {
        if (!arriving(i) || !restored(i)) continue;
        const SDL_FPoint shift{static_cast<float>(worlds[i].mapCol - 1) * 28.f * left,
                               static_cast<float>(worlds[i].mapRow - 1) * 28.f * left};
        const SDL_Color fade{255, 255, 255, static_cast<Uint8>(std::min(1.f, t * 1.6f) * 255.f)};
        r.drawImage(art.island(i).edge, at(worlds[i].mapCol, worlds[i].mapRow, shift), fade);
        r.drawImage(art.island(i).face, at(worlds[i].mapCol, worlds[i].mapRow, shift), fade);
    }
}

void drawMap(Renderer& r, const MapArt& art, const WorldDatabase& db, const ProgressState& progress,
             const MenuList& menu, const MapLook& look) {
    const Camera screen{kW, kH};
    const auto& worlds = db.worlds();
    const auto& items = menu.items();
    const float gridW = kMapCellW * 3.f, gridH = kMapCellH * 3.f;

    r.drawImage(look.theme.page, {0.f, 0.f, kW, kH});
    r.fillRect({kMapOrigin.x - 6.f, kMapOrigin.y - 6.f, gridW + 12.f, gridH + 12.f}, kBoard, screen);
    for (const float x : {kMapOrigin.x - 36.f, kMapOrigin.x + gridW + 4.f}) // framing posts
        r.drawImage(look.theme.side, {x, kMapOrigin.y, 32.f, gridH});

    drawWorldMap(r, art, db, progress, kMapOrigin, 1.f, look.reveal);

    for (std::size_t i = 0; i < worlds.size(); ++i) {
        const int row = static_cast<int>(i);
        const IslandState state = islandState(db, progress, i);
        SDL_FRect cell = mapCellRect(worlds[i]);
        const bool selected = menu.selected() == row;
        const bool down = selected && items[i].enabled && look.pressed == row;
        if (down) cell.y += 1.f;

        if (state == IslandState::Missing) {
            padlock(r, screen, {cell.x + cell.w * 0.5f, cell.y + cell.h * 0.5f},
                    {150, 128, 100, 255}, kBoard);
        } else {
            const SDL_FRect badge{cell.x + 8.f, cell.y + cell.h - 20.f, 16.f, 14.f};
            drawBox(r, badge, kInk, kPaper);
            drawCentered(r, badge.x + badge.w * 0.5f, badge.y + 3.f, std::to_string(i + 1), kInk);
            if (progress.completedCount(worlds[i]) == worlds[i].levelCount) { // flag
                r.fillRect({cell.x + cell.w - 22.f, cell.y + 10.f, 2.f, 18.f}, kInk, screen);
                r.fillRect({cell.x + cell.w - 20.f, cell.y + 10.f, 10.f, 7.f}, {200, 70, 50, 255},
                           screen);
            }
        }
        if (look.reveal.progress < 1.f && contains(look.reveal.islands, i)) { // a golden glint
            const float glint = std::sin(look.reveal.progress * 3.14159265f);
            r.fillRect(cell, {255, 220, 110, static_cast<Uint8>(std::max(0.f, glint) * 110.f)},
                       screen);
        }
        if (selected) {
            const SDL_Color ring = !items[i].enabled ? SDL_Color{170, 160, 150, 255}
                                   : down            ? SDL_Color{215, 155, 60, 255}
                                                     : kGold;
            frame(r, screen, cell, 4.f, kInk);
            frame(r, screen, {cell.x + 1.f, cell.y + 1.f, cell.w - 2.f, cell.h - 2.f}, 2.f, ring);
        }
    }

    const bool onBack = menu.selected() == static_cast<int>(worlds.size());
    const bool backDown = onBack && look.pressed == menu.selected();
    drawBox(r, kBack, kInk, backDown ? look.theme.pressed : onBack ? look.theme.selected : kPaper);
    drawCentered(r, kBack.x + kBack.w * 0.5f, kBack.y + 6.f + (backDown ? 1.f : 0.f), "Back", kInk);

    const std::string title = mapTitle(db, progress);
    const float titleW = static_cast<float>(title.size() * 8) + 20.f;
    const SDL_FRect plate{(kW - titleW) * 0.5f, 5.f, titleW, 20.f};
    drawBox(r, plate, look.theme.frame, look.theme.paper);
    drawCentered(r, kW * 0.5f, plate.y + 6.f, title, look.theme.title);
    for (const float x : {plate.x - 46.f, plate.x + plate.w + 6.f})
        r.drawImage(look.theme.crest, {x, 3.f, 40.f, 24.f});

    drawBox(r, {kMapOrigin.x, 299.f, gridW, 58.f}, look.theme.frame, look.theme.paper);
    std::string info = look.backHint; // what is highlighted
    if (!onBack) {
        const auto i = static_cast<std::size_t>(menu.selected());
        info = worlds[i].name + " - " +
               (items[i].enabled ? "Levels complete: " + items[i].status : items[i].status);
    }
    drawCentered(r, kW * 0.5f, 305.f, info, look.theme.text);

    // One slot per map piece, filled when found.
    const float slot = 20.f;
    const float left = kW * 0.5f - static_cast<float>(worlds.size()) * slot * 0.5f;
    for (std::size_t i = 0; i < worlds.size(); ++i) {
        const bool owned = progress.ownsMapPiece(worlds[i].mapPiece);
        const float x = left + static_cast<float>(i) * slot;
        drawBox(r, {x + 2.f, 318.f, 16.f, 16.f}, kInk,
                owned ? kGold : SDL_Color{215, 207, 190, 255});
        if (owned) drawCentered(r, x + 10.f, 322.f, std::to_string(i + 1), kInk);
    }
    drawCentered(r, kW * 0.5f, 342.f, look.footer, look.theme.text);
}

} // namespace pp::screens
