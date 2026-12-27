#include "ui/screens/MapScreen.hpp"

#include "core/Camera.hpp"
#include "ui/SelectMenus.hpp"

#include <cmath>

namespace pp::screens {

namespace {
constexpr float kW = 640.f, kH = 360.f;
constexpr float kHalfW = 36.f, kHalfH = 24.f; // half of an island's click area
constexpr SDL_FRect kBack{12.f, 10.f, 64.f, 20.f};

constexpr SDL_Color kInk{60, 45, 35, 255};
constexpr SDL_Color kPaper{245, 235, 210, 255};
constexpr SDL_Color kGold{250, 205, 80, 255};
constexpr SDL_Color kGoldDown{215, 155, 60, 255};
constexpr SDL_Color kSea{150, 190, 195, 255};

// A filled ellipse built from one-pixel-high strips.
void ellipse(Renderer& r, const Camera& cam, SDL_FPoint c, float rx, float ry, SDL_Color color) {
    for (float dy = -ry; dy <= ry; dy += 1.f) {
        const float half = rx * std::sqrt(1.f - (dy * dy) / (ry * ry));
        r.fillRect({c.x - half, c.y + dy, half * 2.f, 1.f}, color, cam);
    }
}

void text(Renderer& r, float centerX, float y, const std::string& s, SDL_Color color = kInk) {
    r.drawDebugText(centerX - static_cast<float>(s.size() * 8) * 0.5f, y, s, color);
}
// A little scenery so islands differ at a glance. Locked islands keep their rocks only.
void motif(Renderer& r, const Camera& cam, SDL_FPoint p, std::size_t island) {
    if (island == 0) { // bamboo
        for (const float dx : {-19.f, -14.f, 15.f}) {
            r.fillRect({p.x + dx, p.y - 16.f, 2.f, 16.f}, {46, 92, 52, 255}, cam);
            r.fillRect({p.x + dx - 3.f, p.y - 17.f, 8.f, 2.f}, {70, 130, 66, 255}, cam);
        }
    } else if (island == 1) { // the sunken temple
        r.fillRect({p.x - 22.f, p.y - 16.f, 16.f, 3.f}, kInk, cam);
        for (const float dx : {-20.f, -15.f, -10.f})
            r.fillRect({p.x + dx, p.y - 13.f, 2.f, 10.f}, kInk, cam);
    } else { // uncharted
        ellipse(r, cam, {p.x - 16.f, p.y - 6.f}, 7.f, 5.f, {88, 90, 98, 255});
    }
}

void compass(Renderer& r, const Camera& cam, SDL_FPoint c) {
    ellipse(r, cam, c, 15.f, 15.f, kInk);
    ellipse(r, cam, c, 13.f, 13.f, kPaper);
    r.fillRect({c.x - 1.f, c.y - 11.f, 2.f, 11.f}, {200, 70, 50, 255}, cam);
    r.fillRect({c.x - 1.f, c.y, 2.f, 11.f}, kInk, cam);
    r.fillRect({c.x - 9.f, c.y - 1.f, 18.f, 2.f}, kInk, cam);
    text(r, c.x, c.y - 26.f, "N");
}
} // namespace

std::vector<SDL_FPoint> mapPositions(const WorldDatabase& db) {
    std::vector<SDL_FPoint> at;
    for (const WorldDef& w : db.worlds()) at.push_back({w.mapX, w.mapY});
    return at;
}

std::vector<SDL_FRect> mapHitRects(const WorldDatabase& db) {
    std::vector<SDL_FRect> rects;
    for (const SDL_FPoint p : mapPositions(db))
        rects.push_back({p.x - kHalfW, p.y - kHalfH, kHalfW * 2.f, kHalfH * 2.f});
    rects.push_back(kBack);
    return rects;
}

std::vector<MenuItem> mapItems(const WorldDatabase& db, const ProgressState& progress) {
    std::vector<MenuItem> items = worldSelectItems(db, progress);
    items.push_back({"Back", "", true});
    return items;
}

void drawMap(Renderer& r, const WorldDatabase& db, const ProgressState& progress,
             const MenuList& menu, const MapLook& look) {
    const Camera screen{kW, kH};
    const auto at = mapPositions(db);
    const auto& worlds = db.worlds();
    const auto& items = menu.items();

    r.fillRect({0.f, 0.f, kW, kH}, kPaper, screen);
    r.fillRect({6.f, 42.f, kW - 12.f, 242.f}, kInk, screen);
    r.fillRect({8.f, 44.f, kW - 16.f, 238.f}, kSea, screen);
    for (int row = 0; row < 8; ++row) { // wave marks
        for (int col = 0; col < 9; ++col) {
            const float x = 30.f + static_cast<float>(col) * 68.f + static_cast<float>(row % 2) * 30.f;
            const float y = 54.f + static_cast<float>(row) * 29.f;
            r.fillRect({x, y, 9.f, 1.f}, {200, 225, 225, 255}, screen);
        }
    }
    text(r, kW * 0.5f, 14.f, "ADVENTURE MAP");

    // The sea route: charted once the map piece for that leg is found.
    for (std::size_t i = 0; i + 1 < worlds.size(); ++i) {
        const bool charted = progress.ownsMapPiece(worlds[i].mapPiece);
        const float size = charted ? 4.f : 2.f;
        const SDL_Color c = charted ? kInk : SDL_Color{105, 140, 150, 255};
        for (int step = 1; step < 9; ++step) {
            const float t = static_cast<float>(step) / 9.f;
            const float x = at[i].x + (at[i + 1].x - at[i].x) * t;
            const float y = at[i].y + (at[i + 1].y - at[i].y) * t;
            r.fillRect({x - size * 0.5f, y - size * 0.5f, size, size}, c, screen);
        }
    }

    for (std::size_t i = 0; i < worlds.size(); ++i) {
        const int row = static_cast<int>(i);
        const bool selected = menu.selected() == row;
        const bool down = selected && items[i].enabled && look.pressed == row;
        const bool unlocked = progress.worldUnlocked(db, i);
        const SDL_FPoint p{at[i].x, at[i].y + (down ? 1.f : 0.f)};
        if (selected) ellipse(r, screen, p, 36.f, 23.f, down ? kGoldDown : kGold);
        ellipse(r, screen, {p.x, p.y + 1.f}, 35.f, 21.f, {200, 225, 225, 255}); // surf
        ellipse(r, screen, p, 32.f, 19.f, unlocked ? SDL_Color{230, 205, 140, 255}
                                                    : SDL_Color{140, 140, 140, 255});
        const SDL_Color land = !unlocked          ? SDL_Color{110, 112, 118, 255}
                               : items[i].enabled ? SDL_Color{95, 155, 80, 255}
                                                  : SDL_Color{150, 165, 120, 255};
        ellipse(r, screen, {p.x, p.y - 2.f}, 26.f, 13.f, land);
        motif(r, screen, p, i);
        text(r, p.x, p.y - 6.f, std::to_string(i + 1), {255, 250, 235, 255});
        if (!unlocked) { // padlock
            r.fillRect({p.x + 11.f, p.y - 14.f, 8.f, 7.f}, kInk, screen);
            r.fillRect({p.x + 10.f, p.y - 8.f, 10.f, 8.f}, kInk, screen);
            r.fillRect({p.x + 13.f, p.y - 12.f, 4.f, 4.f}, land, screen);
        } else if (progress.completedCount(worlds[i]) == worlds[i].levelCount) { // flag
            r.fillRect({p.x + 14.f, p.y - 20.f, 2.f, 18.f}, kInk, screen);
            r.fillRect({p.x + 16.f, p.y - 20.f, 10.f, 7.f}, {200, 70, 50, 255}, screen);
        }
    }

    compass(r, screen, {44.f, 250.f});

    const bool onBack = menu.selected() == static_cast<int>(worlds.size());
    const bool backDown = onBack && look.pressed == menu.selected();
    r.fillRect(kBack, kInk, screen);
    r.fillRect({kBack.x + 2.f, kBack.y + 2.f, kBack.w - 4.f, kBack.h - 4.f},
               backDown ? kGoldDown : onBack ? kGold : kPaper, screen);
    text(r, kBack.x + kBack.w * 0.5f, kBack.y + 6.f + (backDown ? 1.f : 0.f), "Back");

    // What is highlighted.
    if (onBack) {
        text(r, kW * 0.5f, 292.f, "Return to the HUB");
    } else {
        const auto i = static_cast<std::size_t>(menu.selected());
        text(r, kW * 0.5f, 290.f, worlds[i].name);
        const std::string status = items[i].enabled
                                       ? "Levels complete: " + items[i].status
                                       : items[i].status;
        text(r, kW * 0.5f, 303.f, status);
    }

    // One slot per map piece, filled when found.
    int found = 0;
    const float slot = 20.f;
    const float left = kW * 0.5f - static_cast<float>(worlds.size()) * slot * 0.5f;
    for (std::size_t i = 0; i < worlds.size(); ++i) {
        const bool owned = progress.ownsMapPiece(worlds[i].mapPiece);
        found += owned ? 1 : 0;
        const float x = left + static_cast<float>(i) * slot;
        r.fillRect({x + 2.f, 318.f, 16.f, 16.f}, kInk, screen);
        r.fillRect({x + 3.f, 319.f, 14.f, 14.f}, owned ? kGold : SDL_Color{215, 207, 190, 255}, screen);
        if (owned) text(r, x + 10.f, 322.f, std::to_string(i + 1));
    }
    r.drawDebugText(left - 72.f, 322.f, "Pieces", kInk);
    r.drawDebugText(left + static_cast<float>(worlds.size()) * slot + 8.f, 322.f,
                    std::to_string(found) + "/" + std::to_string(worlds.size()), kInk);

    text(r, kW * 0.5f, 344.f, look.footer);
}

} // namespace pp::screens
