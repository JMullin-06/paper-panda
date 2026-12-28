#include "ui/screens/LevelSelectScreen.hpp"

#include "core/Camera.hpp"
#include "ui/SelectMenus.hpp"

#include <algorithm>
#include <filesystem>

namespace pp::screens {

namespace {
constexpr float kW = 640.f, kH = 360.f;
constexpr float kCardW = 108.f, kCardH = 160.f, kCardY = 92.f, kGap = 12.f;
constexpr SDL_FRect kBack{12.f, 10.f, 64.f, 20.f};

constexpr SDL_Color kInk{60, 45, 35, 255};
constexpr SDL_Color kPaper{245, 235, 210, 255};
constexpr SDL_Color kGrey{175, 170, 160, 255};
constexpr SDL_Color kGold{250, 205, 80, 255};
constexpr SDL_Color kGoldDown{215, 155, 60, 255};
constexpr SDL_Color kWhite{255, 255, 255, 255};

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

LevelSelectArt::LevelSelectArt(Renderer& renderer, const SelectDef& def, int levelCount)
    : colors(def) {
    const auto load = [&](const std::string& name) {
        return renderer.loadImage((std::filesystem::path(def.art) / (name + ".png")).string());
    };
    title = load("title");
    card = load("card");
    cardLocked = load("card_locked");
    select = load("select");
    plate = load("plate");
    lock = load("lock");
    seal = load("seal");
    statusNew = load("status_new");
    statusDone = load("status_done");
    statusLocked = load("status_locked");
    statusSoon = load("status_soon");
    for (int n = 1; n <= levelCount; ++n) {
        pictures.push_back(load("level_" + std::to_string(n)));
        badges.push_back(load("badge_" + std::to_string(n)));
    }
}

std::vector<SDL_FRect> levelHitRects(int levelCount) {
    std::vector<SDL_FRect> rects;
    const float total = static_cast<float>(levelCount) * (kCardW + kGap) - kGap;
    float x = (kW - total) * 0.5f;
    for (int n = 0; n < levelCount; ++n, x += kCardW + kGap)
        rects.push_back({x, kCardY, kCardW, kCardH});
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
    return "Ready to play.";
}

namespace {

// A plate of any width: the ends of the image keep their shape, the middle stretches.
void plate(Renderer& r, const Camera& cam, const LevelSelectArt* art, const SDL_FRect& at,
           SDL_Color fill) {
    if (!art) {
        box(r, cam, at, fill);
        return;
    }
    constexpr float kEnd = 12.f;
    const float w = art->plate.width(), h = art->plate.height();
    r.drawRegion(art->plate, {0.f, 0.f, kEnd, h}, {at.x, at.y, kEnd, at.h}, 255);
    r.drawRegion(art->plate, {kEnd, 0.f, w - kEnd * 2.f, h},
                 {at.x + kEnd, at.y, at.w - kEnd * 2.f, at.h}, 255);
    r.drawRegion(art->plate, {w - kEnd, 0.f, kEnd, h}, {at.x + at.w - kEnd, at.y, kEnd, at.h}, 255);
}

void image(Renderer& r, const Texture& tex, float x, float y, SDL_Color tint = kWhite) {
    r.drawImage(tex, {x, y, tex.width(), tex.height()}, tint);
}

// The same card for every level: only its picture and number differ.
void artCard(Renderer& r, const LevelSelectArt& art, const SDL_FRect& a, std::size_t level,
             const std::string& status, bool enabled) {
    image(r, enabled ? art.card : art.cardLocked, a.x, a.y);
    image(r, art.badges[level], a.x + 8.f, a.y + 9.f);
    image(r, art.pictures[level], a.x + 8.f, a.y + 30.f,
          enabled ? kWhite : SDL_Color{120, 116, 108, 255});
    if (status == "DONE") image(r, art.seal, a.x + 76.f, a.y + 32.f);
    if (status == "LOCKED")
        image(r, art.lock, a.x + (a.w - art.lock.width()) * 0.5f, a.y + 59.f);
    const Texture& ribbon = status == "DONE"     ? art.statusDone
                            : status == "NEW"    ? art.statusNew
                            : status == "LOCKED" ? art.statusLocked
                                                 : art.statusSoon;
    image(r, ribbon, a.x + 8.f, a.y + 130.f);
}

void plainCard(Renderer& r, const Camera& cam, const SDL_FRect& a, std::size_t level,
               const std::string& status, bool enabled, SDL_Color accent) {
    const float mid = a.x + a.w * 0.5f;
    box(r, cam, a, enabled ? kPaper : SDL_Color{215, 207, 190, 255});
    r.fillRect({a.x + 6.f, a.y + 6.f, a.w - 12.f, 22.f}, enabled ? accent : kGrey, cam);
    text(r, mid, a.y + 13.f, std::to_string(level + 1), {255, 250, 235, 255});
    text(r, mid, a.y + 68.f, "Level " + twoDigits(static_cast<int>(level) + 1));
    text(r, mid, a.y + a.h - 24.f, status == "COMING SOON" ? "SOON" : status);
}

} // namespace

void drawLevelSelect(Renderer& r, const WorldDef& world, const ProgressState& progress,
                     const MenuList& menu, const LevelSelectLook& look) {
    const Camera screen{kW, kH};
    const auto rects = levelHitRects(world.levelCount);
    const auto& items = menu.items();
    const LevelSelectArt* art = look.art;
    const SDL_Color ink = art ? art->colors.ink : kInk;
    const SDL_Color highlight = art ? art->colors.highlight : kGold;
    const SDL_Color pressed = art ? art->colors.pressed : kGoldDown;
    const SDL_Color resting = art ? art->colors.resting : kGrey; // the cursor on a locked card

    if (art) {
        image(r, art->title, (kW - art->title.width()) * 0.5f, 34.f);
    } else {
        box(r, screen, {120.f, 44.f, 400.f, 28.f}, kPaper);
        text(r, kW * 0.5f, 54.f, world.name);
    }

    // The trail between the levels: marked as far as you have cleared.
    for (int i = 0; i + 1 < world.levelCount; ++i) {
        const float from = rects[static_cast<std::size_t>(i)].x + kCardW;
        const bool walked = progress.levelComplete(world.id, i + 1);
        for (int dot = 0; dot < 2; ++dot)
            r.fillRect({from + 2.f + static_cast<float>(dot) * 5.f, kCardY + 74.f, 3.f, 4.f},
                       walked ? highlight : resting, screen);
    }

    for (int i = 0; i < world.levelCount; ++i) {
        const auto level = static_cast<std::size_t>(i);
        const bool selected = menu.selected() == i;
        const bool enabled = items[level].enabled;
        const bool down = selected && enabled && look.pressed == i;
        SDL_FRect a = rects[level];
        if (down) a.y += 1.f;
        if (selected) {
            const SDL_Color mark = down ? pressed : enabled ? highlight : resting;
            if (art)
                image(r, art->select, a.x - 6.f, a.y - 6.f, mark);
            else
                r.fillRect({a.x - 4.f, a.y - 4.f, a.w + 8.f, a.h + 8.f}, mark, screen);
        }
        if (art && level < art->pictures.size())
            artCard(r, *art, a, level, items[level].status, enabled);
        else
            plainCard(r, screen, a, level, items[level].status, enabled, look.accent);
    }

    const bool onBack = menu.selected() == world.levelCount;
    const bool backDown = onBack && look.pressed == menu.selected();
    if (onBack)
        r.fillRect({kBack.x - 3.f, kBack.y - 3.f, kBack.w + 6.f, kBack.h + 6.f},
                   backDown ? pressed : highlight, screen);
    plate(r, screen, art, kBack, kPaper);
    text(r, kBack.x + kBack.w * 0.5f, kBack.y + 6.f + (backDown ? 1.f : 0.f), "Back", ink);

    plate(r, screen, art, {140.f, 270.f, 360.f, 26.f}, kPaper);
    text(r, kW * 0.5f, 279.f,
         onBack ? "Return to the adventure map"
                : levelDetail(world, progress, menu.selected() + 1),
         ink);
    const float width = std::min(kW - 16.f, static_cast<float>(look.footer.size() * 8) + 32.f);
    plate(r, screen, art, {(kW - width) * 0.5f, 326.f, width, 24.f}, kPaper);
    text(r, kW * 0.5f, 334.f, look.footer, ink);
}

} // namespace pp::screens
