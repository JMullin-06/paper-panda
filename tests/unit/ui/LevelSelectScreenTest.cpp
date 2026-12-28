#include "ui/screens/LevelSelectScreen.hpp"

#include "TestSupport.hpp"
#include "ui/Navigator.hpp"

#include <gtest/gtest.h>

#include <filesystem>

using namespace pp;

namespace {
// Level files are looked up from the game's folder, so stand there while a test runs.
struct LevelSelect : ::testing::Test {
    std::filesystem::path before = std::filesystem::current_path();
    void SetUp() override {
        std::filesystem::current_path(test::assetPath("").parent_path().parent_path());
    }
    void TearDown() override {
        std::filesystem::current_path(before);
    }
    WorldDatabase db = WorldDatabase::load(test::assetPath("data/worlds.json"));
    ProgressState progress;
    const WorldDef& world() const {
        return db.worlds()[0];
    }
};
} // namespace

TEST_F(LevelSelect, LevelsUnlockOneAtATime) {
    for (int done = 0; done < 5; ++done) {
        const auto items = screens::levelItems(world(), progress);
        ASSERT_EQ(items.size(), 6u);
        for (int i = 0; i < 5; ++i)
            EXPECT_EQ(items[static_cast<std::size_t>(i)].enabled, i <= done) << done << " " << i;
        progress.markLevelComplete(world().id, done + 1);
    }
}

TEST_F(LevelSelect, TheDetailLineExplainsEachState) {
    EXPECT_EQ(screens::levelDetail(world(), progress, 1), "Ready to play.");
    EXPECT_EQ(screens::levelDetail(world(), progress, 2), "Finish Level 01 to unlock.");
    for (int n = 1; n <= 4; ++n) progress.markLevelComplete(world().id, n);
    EXPECT_EQ(screens::levelDetail(world(), progress, 5), "Ready to play.");
    EXPECT_EQ(screens::levelDetail(world(), progress, 1), "Complete. Play it again any time.");
}

TEST_F(LevelSelect, EveryCardIsTheSameSizeAndNothingOverlaps) {
    const auto rects = screens::levelHitRects(5);
    ASSERT_EQ(rects.size(), 6u);
    for (std::size_t i = 1; i < 5; ++i) {
        EXPECT_EQ(rects[i].w, rects[0].w) << i;
        EXPECT_EQ(rects[i].h, rects[0].h) << i;
        EXPECT_EQ(rects[i].y, rects[0].y) << i;
    }
    for (std::size_t i = 0; i < rects.size(); ++i) {
        const SDL_FRect& a = rects[i];
        EXPECT_TRUE(a.x >= 0 && a.y >= 0 && a.x + a.w <= 640 && a.y + a.h <= 360) << i;
        for (std::size_t j = i + 1; j < rects.size(); ++j)
            EXPECT_FALSE(SDL_HasRectIntersectionFloat(&a, &rects[j])) << i << " and " << j;
    }
}

TEST_F(LevelSelect, ArrowsWalkTheCardsAndReachBack) {
    MenuList menu;
    menu.setItems(screens::levelItems(world(), progress));
    const auto areas = screens::levelHitRects(5);
    Navigator nav;
    const auto press = [&](bool NavKeys::*key) {
        NavKeys keys;
        keys.*key = true;
        nav.updateSpatial(menu, areas, keys, Pointer{});
    };
    for (int i = 1; i < 5; ++i) {
        press(&NavKeys::right);
        EXPECT_EQ(menu.selected(), i);
    }
    for (int i = 3; i >= 0; --i) {
        press(&NavKeys::left);
        EXPECT_EQ(menu.selected(), i);
    }
    press(&NavKeys::up);
    EXPECT_EQ(menu.selected(), 5) << "Back";
    press(&NavKeys::down);
    EXPECT_EQ(menu.selected(), 0);
}

TEST_F(LevelSelect, TheBambooForestNamesItsArtInData) {
    const auto themes = ThemeDatabase::load(test::assetPath("data/themes.json"));
    const ThemeDef* bamboo = themes.find("bamboo_forest");
    ASSERT_NE(bamboo, nullptr);
    ASSERT_EQ(bamboo->select.art, "assets/ui/bamboo");
    std::vector<std::string> names{"title",       "card",          "card_locked", "select",
                                   "plate",       "lock",          "seal",        "status_new",
                                   "status_done", "status_locked", "status_soon"};
    for (int n = 1; n <= world().levelCount; ++n) {
        names.push_back("level_" + std::to_string(n));
        names.push_back("badge_" + std::to_string(n));
    }
    for (const std::string& name : names)
        EXPECT_TRUE(std::filesystem::exists(bamboo->select.art + "/" + name + ".png")) << name;
}
