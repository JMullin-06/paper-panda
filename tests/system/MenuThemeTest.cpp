// System: each place's menu has its own look, and the look never moves anything.
#include "GameTestAccess.hpp"

#include <algorithm>
#include <cmath>
#include <stb_image.h>
#include <vector>

using namespace pp;
using State = GameTestAccess::State;

namespace {

double luminance(SDL_Color c) {
    const auto linear = [](int v) {
        const double s = v / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(c.r) + 0.7152 * linear(c.g) + 0.0722 * linear(c.b);
}

double contrast(SDL_Color a, SDL_Color b) {
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

// The colour of one logical pixel of the current frame.
SDL_Color pixel(GameTestAccess& g, const std::filesystem::path& file, int x, int y) {
    g.skipAnimation();
    g.frame(file);
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load(file.string().c_str(), &w, &h, &comp, 4);
    EXPECT_NE(px, nullptr);
    if (!px)
        return {};
    const unsigned char* p = px + (y * w + x) * 4;
    const SDL_Color out{p[0], p[1], p[2], 255};
    stbi_image_free(px);
    return out;
}

bool same(SDL_Color a, SDL_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

} // namespace

TEST(MenuTheme, EveryPlaceHasItsOwnReadableLook) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    std::vector<SDL_Color> papers;
    for (const ThemeId id :
         {ThemeId::Hub, ThemeId::Shop, ThemeId::Colosseum, ThemeId::Shrine, ThemeId::Boat}) {
        const UiTheme& t = g.themeArt(id);
        EXPECT_FLOAT_EQ(t.page.width(), 640.f);
        EXPECT_FLOAT_EQ(t.page.height(), 360.f);
        EXPECT_LE(t.crest.width(), 392.f); // no wider than the narrowest panel
        EXPECT_FLOAT_EQ(t.side.height(), 240.f);
        for (const SDL_Color ground : {t.paper, t.selected, t.pressed})
            EXPECT_GE(contrast(t.text, ground), 4.5) << static_cast<int>(id);
        EXPECT_GE(contrast(t.title, t.paper), 4.5) << static_cast<int>(id);
        for (const SDL_Color& other : papers)
            EXPECT_FALSE(same(other, t.paper)) << static_cast<int>(id);
        papers.push_back(t.paper);
    }
}

TEST(MenuTheme, EachScreenWearsItsPlace) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    g.openMenu();
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    g.click("New Game");
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    g.key(SDL_SCANCODE_ESCAPE);
    g.click("Settings");
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    g.click("Controls");
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    for (int i = 0; i < 3; ++i)
        g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Hub);

    for (const auto& [place, theme] : {std::pair{"shop", ThemeId::Shop},
                                       {"colosseum", ThemeId::Colosseum},
                                       {"ancient", ThemeId::Shrine},
                                       {"boat", ThemeId::Boat}}) {
        g.visit(place);
        EXPECT_EQ(g.theme(), theme) << place;
        g.key(SDL_SCANCODE_ESCAPE);
    }
}

TEST(MenuTheme, TheAdventurePauseMenuMatchesTheHubOne) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const UiTheme& hub = g.themeArt(ThemeId::Hub);
    // Just inside the panel's left edge, clear of rows and text.
    g.openMenu();
    EXPECT_TRUE(same(pixel(g, dir / "a.png", 132, 180), hub.paper));
    g.key(SDL_SCANCODE_ESCAPE);
    g.startFirstLevel();
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Paused);
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    EXPECT_TRUE(same(pixel(g, dir / "b.png", 132, 180), hub.paper));
}

TEST(MenuTheme, ThemedMenusWorkWithMouseAndKeysAtAnyWindowShape) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    for (const auto& [w, h] : {std::pair{640, 360}, {1280, 960}, {1500, 640}}) {
        g.resize(w, h);
        for (const bool whole : {false, true}) {
            g.useIntegerScaling(whole);
            for (const char* place : {"colosseum", "ancient"}) {
                g.visit(place);
                g.click("Leave");
                EXPECT_EQ(g.state(), State::Hub) << place << ' ' << w << 'x' << h;
                g.visit(place);
                g.key(SDL_SCANCODE_RETURN);
                EXPECT_EQ(g.state(), State::Hub) << place << ' ' << w << 'x' << h;
            }
            g.visit("shop");
            g.click("Back");
            EXPECT_EQ(g.state(), State::Hub) << w << 'x' << h;
            g.openMenu();
            g.click("Settings");
            EXPECT_EQ(g.state(), State::Settings) << w << 'x' << h;
            g.click("Back");
            g.click("Continue");
            EXPECT_EQ(g.state(), State::Hub) << w << 'x' << h;
        }
    }
}

TEST(MenuTheme, TheInventoryAndInLevelPopupsWearTheHubTheme) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const UiTheme& hub = g.themeArt(ThemeId::Hub);

    g.openMenu();
    g.click("Inventory");
    ASSERT_EQ(g.state(), State::Inventory);
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    // Inside the title card, clear of the title and the tabs.
    EXPECT_TRUE(same(pixel(g, dir / "inventory.png", 145, 20), hub.paper));
    g.key(SDL_SCANCODE_ESCAPE);
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Hub);

    g.startFirstLevel();
    g.die();
    g.tick(120);
    ASSERT_EQ(g.state(), State::Dead);
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    EXPECT_TRUE(same(pixel(g, dir / "dead.png", 132, 180), hub.paper));
    g.key(SDL_SCANCODE_RETURN); // respawn
    g.finish();
    g.tick(60);
    ASSERT_EQ(g.state(), State::LevelComplete);
    EXPECT_EQ(g.theme(), ThemeId::Hub);
}
