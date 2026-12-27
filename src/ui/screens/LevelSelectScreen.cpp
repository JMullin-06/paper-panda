#include "ui/screens/LevelSelectScreen.hpp"

#include "core/Camera.hpp"
#include "ui/SelectMenus.hpp"

#include <algorithm>

namespace pp::screens {

namespace {
constexpr float kW = 640.f, kH = 360.f;
constexpr float kCardW = 84.f, kBossW = 128.f, kGap = 16.f;
constexpr SDL_FRect kBack{12.f, 10.f, 64.f, 20.f};

constexpr SDL_Color kInk{60, 45, 35, 255};
constexpr SDL_Color kPaper{245, 235, 210, 255};
constexpr SDL_Color kGrey{175, 170, 160, 255};
constexpr SDL_Color kGold{250, 205, 80, 255};
constexpr SDL_Color kGoldDown{215, 155, 60, 255};

void text(Renderer& r, float centerX, float y, const std::string& s, SDL_Color color = kInk) {
    r.drawDebugText(centerX - static_cast<float>(s.size() * 8) * 0.5f, y, s, color);
}

void box(Renderer& r, const Camera& cam, const SDL_FRect& a, SDL_Color fill, float border = 2.f,
         SDL_Color edge = kInk) {
    r.fillRect(a, edge, cam);
    r.fillRect({a.x + border, a.y + border, a.w - border * 2.f, a.h - border * 2.f}, fill, cam);
}

std::string twoDigits(int n) {
    return (n < 10 ? "0" : "") + std::to_string(n);
}
} // namespace

std::vector<SDL_FRect> levelHitRects(int levelCount) {
    std::vector<SDL_FRect> rects;
    const float total = static_cast<float>(levelCount - 1) * (kCardW + kGap) + kBossW;
    float x = (kW - total) * 0.5f;
    for (int n = 1; n < levelCount; ++n, x += kCardW + kGap) rects.push_back({x, 132.f, kCardW, 96.f});
    rects.push_back({x, 112.f, kBossW, 136.f});
    rects.push_back(kBack);
    return rects;
}

std::vector<MenuItem> levelItems(const WorldDef& world, const ProgressState& progress) {
    std::vector<MenuItem> items = levelSelectItems(world, progress);
    items.push_back({"Back", "", true});
    return items;
}

std::string levelDetail(const WorldDef& world, const ProgressState& progress, int levelNumber) {
    const std::string status =
        levelSelectItems(world, progress)[static_cast<std::size_t>(levelNumber - 1)].status;
    if (status == "DONE") return "Complete. Play it again any time.";
    if (status == "COMING SOON") return "Coming soon.";
    if (status == "LOCKED") return "Finish Level " + twoDigits(levelNumber - 1) + " to unlock.";
    return levelNumber == world.levelCount ? "The boss is waiting." : "Ready to play.";
}

void drawLevelSelect(Renderer& r, const WorldDef& world, const ProgressState& progress,
                     const MenuList& menu, const LevelSelectLook& look) {
    const Camera screen{kW, kH};
    const auto rects = levelHitRects(world.levelCount);
    const auto& items = menu.items();

    box(r, screen, {140.f, 8.f, 360.f, 24.f}, kPaper);
    text(r, kW * 0.5f, 16.f, world.name);

    // The trail between the levels: inked as far as you have cleared.
    for (int i = 0; i + 1 < world.levelCount; ++i) {
        const float from = rects[static_cast<std::size_t>(i)].x + kCardW;
        const bool walked = progress.levelComplete(world.id, i + 1);
        for (int dot = 0; dot < 3; ++dot)
            r.fillRect({from + 2.f + static_cast<float>(dot) * 5.f, 178.f, 3.f, 4.f},
                       walked ? kInk : kGrey, screen);
    }

    for (int i = 0; i < world.levelCount; ++i) {
        const bool boss = i + 1 == world.levelCount;
        const bool selected = menu.selected() == i;
        const bool enabled = items[static_cast<std::size_t>(i)].enabled;
        const bool down = selected && enabled && look.pressed == i;
        SDL_FRect a = rects[static_cast<std::size_t>(i)];
        if (down) a.y += 1.f;
        const float mid = a.x + a.w * 0.5f;
        if (selected)
            r.fillRect({a.x - 4.f, a.y - 4.f, a.w + 8.f, a.h + 8.f}, down ? kGoldDown : kGold, screen);
        const SDL_Color accent = !enabled ? kGrey : boss ? look.bossAccent : look.accent;
        box(r, screen, a, enabled ? kPaper : SDL_Color{215, 207, 190, 255}, boss ? 4.f : 2.f,
            boss ? look.bossAccent : kInk);
        r.fillRect({a.x + 6.f, a.y + 6.f, a.w - 12.f, 22.f}, accent, screen);
        text(r, mid, a.y + 13.f, boss ? "BOSS" : std::to_string(i + 1), {255, 250, 235, 255});
        text(r, mid, a.y + 40.f, "Level " + twoDigits(i + 1));
        const std::string& status = items[static_cast<std::size_t>(i)].status;
        text(r, mid, a.y + a.h - 20.f, status == "COMING SOON" ? "SOON" : status);
        if (boss && !world.mapPiece.empty()) { // the reward
            const bool owned = progress.ownsMapPiece(world.mapPiece);
            box(r, screen, {mid - 12.f, a.y + 58.f, 24.f, 20.f},
                owned ? kGold : SDL_Color{215, 207, 190, 255});
            if (!owned) text(r, mid, a.y + 64.f, "?");
            text(r, mid, a.y + 86.f, owned ? "PIECE FOUND" : "MAP PIECE");
        }
    }

    const bool onBack = menu.selected() == world.levelCount;
    const bool backDown = onBack && look.pressed == menu.selected();
    box(r, screen, kBack, backDown ? kGoldDown : onBack ? kGold : kPaper);
    text(r, kBack.x + kBack.w * 0.5f, kBack.y + 6.f + (backDown ? 1.f : 0.f), "Back");

    box(r, screen, {140.f, 276.f, 360.f, 24.f}, kPaper);
    text(r, kW * 0.5f, 284.f,
         onBack ? "Return to the adventure map"
                : levelDetail(world, progress, menu.selected() + 1));
    const float width = std::min(kW - 16.f, static_cast<float>(look.footer.size() * 8) + 24.f);
    box(r, screen, {(kW - width) * 0.5f, 328.f, width, 22.f}, kPaper);
    text(r, kW * 0.5f, 335.f, look.footer);
}

} // namespace pp::screens
