// Phase 3 readability rules for the Bamboo Forest: the foreground stays on the ground and
// platforms contrast with the sky behind them.
#include "Headless.hpp"
#include "TestSupport.hpp"
#include "render/Theme.hpp"
#include "world/LevelProps.hpp"
#include "world/TiledMap.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <memory>

namespace pp {
namespace {

constexpr const char* kThemes[] = {"bamboo_forest", "bamboo_dusk"};

float luminance(SDL_Color c) {
    const auto lin = [](Uint8 v) {
        const float s = static_cast<float>(v) / 255.f;
        return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * lin(c.r) + 0.7152f * lin(c.g) + 0.0722f * lin(c.b);
}

float contrast(SDL_Color a, SDL_Color b) {
    const float la = luminance(a), lb = luminance(b);
    return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
}

// Image paths in the data files are relative to the game folder.
std::string gameFile(const std::string& relative) {
    return (test::assetPath("data/themes.json").parent_path().parent_path().parent_path() / relative)
        .string();
}

class Island1Readability : public test::HeadlessTest {
  protected:
    ThemeDatabase themes = ThemeDatabase::load(test::assetPath("data/themes.json"));
};

// Anything that fits in the ground can't cover the player or what stands on the floor.
TEST_F(Island1Readability, ForegroundIsAnchoredToTheGroundAndNoTallerThanIt) {
    constexpr float kGroundPx = 64.f; // two tiles under every Island 1 floor
    for (const char* id : kThemes) {
        const ThemeDef* theme = themes.find(id);
        ASSERT_NE(theme, nullptr) << id;
        for (const LayerDef& layer : theme->front) {
            EXPECT_TRUE(layer.anchorGround) << id;
            const Texture tex = renderer().loadImage(gameFile(layer.image));
            EXPECT_LE(tex.height(), kGroundPx) << id << ": " << layer.image;
        }
    }
}

TEST_F(Island1Readability, NothingToInteractWithSitsBehindTheForeground) {
    constexpr float kForegroundPx = 52.f;
    for (int n = 1; n <= 5; ++n) {
        char path[64];
        std::snprintf(path, sizeof path, "levels/bamboo_forest/level_%02d.tmj", n);
        const TiledMap m = TiledMap::load(test::assetPath(path));
        const float top = static_cast<float>(m.height * m.tileHeight) - kForegroundPx;
        for (const TiledObject& o : m.objects) {
            if (o.type == "Hint" || o.type == "BossArena" || o.type == "ArenaSeal")
                continue; // invisible zones
            EXPECT_LT(o.bounds.y, top) << "level " << n << ": " << o.type;
        }
    }
}

TEST_F(Island1Readability, PlatformsContrastWithTheSky) {
    const Texture tiles =
        renderer().loadImage(gameFile("assets/tilesets/placeholder_tiles.png"));

    renderer().beginFrame({0, 0, 0, 255});
    renderer().drawImage(tiles, {0.f, 0.f, tiles.width(), tiles.height()},
                         {255, 255, 255, 255});

    int windowCount = 0;
    std::unique_ptr<SDL_Window*, decltype(&SDL_free)> windows(
        SDL_GetWindows(&windowCount), SDL_free);

    ASSERT_NE(windows, nullptr);
    ASSERT_GT(windowCount, 0);

    SDL_Renderer* sdlRenderer = SDL_GetRenderer(windows.get()[0]);
    ASSERT_NE(sdlRenderer, nullptr);

    SDL_Surface* shot = SDL_RenderReadPixels(sdlRenderer, nullptr);
    ASSERT_NE(shot, nullptr);

    const auto pixel = [shot](int x, int y) {
        SDL_Color c{};
        SDL_ReadSurfacePixel(shot, x, y, &c.r, &c.g, &c.b, &c.a);
        return c;
    };

    const SDL_Color body = pixel(8, 16);     // interior tile
    const SDL_Color lip = pixel(32 + 8, 1);  // top edge of the surface tile

    SDL_DestroySurface(shot);

    EXPECT_GE(contrast(lip, body), 3.f) << "the standing edge must stand out";

    for (const char* id : kThemes) {
        const ThemeDef* theme = themes.find(id);
        ASSERT_NE(theme, nullptr) << id;
        EXPECT_GE(contrast(body, theme->skyBottom), 3.f) << id;
    }
}

TEST_F(Island1Readability, PropsAndSpikesContrastWithBothSkies) {
    for (const char* id : kThemes) {
        const ThemeDef* theme = themes.find(id);
        ASSERT_NE(theme, nullptr) << id;
        EXPECT_GE(contrast(props::kIron, theme->skyBottom), 3.f) << id;
        EXPECT_GE(contrast(props::kSpikeEdge, theme->skyBottom), 3.f) << id;
    }
    for (const SDL_Color accent : props::kLinkColors)
        EXPECT_GE(contrast(accent, props::kIron), 3.f);
}

TEST_F(Island1Readability, EachGateIdGetsItsOwnAccentSharedByItsParts) {
    const std::vector<std::string> gates = {"a", "a", "b", "c"};
    EXPECT_EQ(props::linkIndex(gates, "a"), 0u);
    EXPECT_EQ(props::linkIndex(gates, "b"), 1u);
    EXPECT_EQ(props::linkIndex(gates, "c"), 2u);
}

} // namespace
} // namespace pp
