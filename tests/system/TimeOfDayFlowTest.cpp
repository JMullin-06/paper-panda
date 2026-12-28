// System: the HUB's day passes while you play, and only the HUB is lit by it.
#include "GameTestAccess.hpp"

#include <fstream>
#include <iterator>
#include <stb_image.h>
#include <string>
#include <vector>

using namespace pp;
using State = GameTestAccess::State;

namespace {

#ifdef PP_DEV_TOOLS
constexpr bool kDevTools = true;
#else
constexpr bool kDevTools = false;
#endif

std::string bytes(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Picture {
    int w = 0, h = 0;
    std::vector<unsigned char> rgba;
    SDL_Color at(float x, float y) const {
        const auto i = static_cast<std::size_t>(static_cast<int>(y) * w + static_cast<int>(x)) * 4;
        return {rgba[i], rgba[i + 1], rgba[i + 2], 255};
    }
    double brightness() const {
        double sum = 0;
        for (std::size_t i = 0; i < rgba.size(); i += 4)
            sum += rgba[i] + rgba[i + 1] + rgba[i + 2];
        return sum / (3.0 * w * h);
    }
};

// The whole HUB map at one time of day.
Picture townAt(GameTestAccess& g, double time, const std::filesystem::path& file) {
    g.clock().setTime(time);
    g.screenshotHubMap(file);
    Picture out;
    int comp = 0;
    unsigned char* px = stbi_load(file.string().c_str(), &out.w, &out.h, &comp, 4);
    EXPECT_NE(px, nullptr);
    if (px) {
        out.rgba.assign(px, px + out.w * out.h * 4);
        stbi_image_free(px);
    }
    return out;
}

} // namespace

TEST(TimeOfDayFlow, TimePassesOnTheHubButNotInMenusOrPause) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const double start = g.clock().time();
    g.tick(60);
    EXPECT_NEAR(g.clock().time() - start, 1.0, 1e-4);

    g.openMenu();
    ASSERT_EQ(g.state(), State::Paused);
    const double paused = g.clock().time();
    g.tick(120);
    g.click("Settings");
    g.tick(120);
    EXPECT_EQ(g.clock().time(), paused);
    g.key(SDL_SCANCODE_ESCAPE);
    g.key(SDL_SCANCODE_ESCAPE);

    g.visit("colosseum");
    const double inside = g.clock().time();
    g.tick(120);
    EXPECT_EQ(g.clock().time(), inside);
}

TEST(TimeOfDayFlow, TimePassesInALevelWhichLooksTheSameAllDay) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    g.startFirstLevel();
    const double start = g.clock().time();
    g.tick(60);
    EXPECT_NEAR(g.clock().time() - start, 1.0, 1e-4);

    g.clock().setTime(0.0);
    g.frame(dir / "day.png");
    for (const double time : {300.0, 450.0}) {
        g.clock().setTime(time);
        g.frame(dir / "later.png");
        EXPECT_TRUE(bytes(dir / "day.png") == bytes(dir / "later.png")) << time;
    }
}

TEST(TimeOfDayFlow, NightDarkensTheTownButLightsWindowsAndLanterns) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const Picture day = townAt(g, 0.0, dir / "day.png");
    const Picture sunset = townAt(g, 300.0, dir / "sunset.png");
    const Picture night = townAt(g, 450.0, dir / "night.png");
    EXPECT_LT(sunset.brightness(), day.brightness());
    EXPECT_LT(night.brightness(), sunset.brightness() * 0.8);

    // Open water, far from any light, goes dark and stays blue.
    const SDL_Color sea = night.at(20.f, 600.f);
    EXPECT_LT(sea.r, day.at(20.f, 600.f).r);
    EXPECT_GT(sea.b, sea.r);
    // The glass of the lantern whose post stands at (248, 280).
    const SDL_Color off = day.at(246.f, 280.f - 44.f + 12.f);
    const SDL_Color lit = night.at(246.f, 280.f - 44.f + 12.f);
    EXPECT_GT(lit.r, 220);
    EXPECT_GT(lit.r, lit.b);
    EXPECT_GT(off.b, off.r); // unlit glass is a cool grey
}

TEST(TimeOfDayFlow, TheShrineStaysBlueAndPurpleAtNight) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const Picture night = townAt(g, 450.0, dir / "night.png");
    const SDL_FRect shrine = g.landmark("ancient");
    const SDL_Color floor = night.at(shrine.x + 30.f, shrine.y + 30.f);
    EXPECT_GT(floor.b, 100);
    EXPECT_GT(floor.b, floor.g);
}

TEST(TimeOfDayFlow, F8StepsThePhaseInDebugBuildsOnly) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    g.key(SDL_SCANCODE_F8);
    EXPECT_EQ(g.clock().phase(),
              kDevTools ? hub::DayPhase::Sunset : hub::DayPhase::Day);
}

TEST(TimeOfDayFlow, LitArchesDoNotShowThroughThePandaStandingInFront) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const SDL_FRect arena = g.landmark("colosseum");
    const float x = arena.x + arena.w * 0.5f, bottom = arena.y + arena.h;
    const auto isGateGlow = [](SDL_Color c) { return c.r == 150 && c.g == 84 && c.b == 50; };

    EXPECT_TRUE(isGateGlow(townAt(g, 450.0, dir / "empty.png").at(x, bottom - 12.f)));
    g.standAt({x, bottom + 10.f});
    EXPECT_FALSE(isGateGlow(townAt(g, 450.0, dir / "panda.png").at(x, bottom - 12.f)));
}
