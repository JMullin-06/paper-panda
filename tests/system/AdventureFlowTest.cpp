// System: a whole adventure from the first launch to a restart, once with only the keyboard and
// once with only the mouse. Walking is the one thing that has no mouse control, so the mouse run
// puts the panda at each place and does everything else by clicking. Fights and platforming are
// skipped by teleporting inside the level; the boss counts as already beaten.
#include "GameTestAccess.hpp"

#include <cmath>
#include <initializer_list>

using namespace pp;
using State = GameTestAccess::State;

namespace {

constexpr const char* kIsland = "The Forgotten Bamboo Forest";

class AdventureFlow : public ::testing::Test {
  protected:
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    const SDL_FPoint spawn = g.hubFeet();

    // --- keyboard helpers ---
    // Holds a key until the panda reaches the coordinate, as a player would.
    void walkAxis(float target, bool horizontal) {
        const auto at = [&] { return horizontal ? g.hubFeet().x : g.hubFeet().y; };
        const float start = at();
        if (std::fabs(target - start) <= 2.f) return;
        const bool forward = target > start;
        const SDL_Scancode key = horizontal ? (forward ? SDL_SCANCODE_D : SDL_SCANCODE_A)
                                            : (forward ? SDL_SCANCODE_S : SDL_SCANCODE_W);
        const int ticks = static_cast<int>(std::fabs(target - start) / 2.f); // 120 px/s at 60 Hz
        g.hold(key, ticks);
        ASSERT_NEAR(at(), target, 4.f) << "something is in the way";
    }
    struct Leg {
        float x, y;
    };
    void walk(std::initializer_list<Leg> legs) {
        for (const Leg leg : legs) {
            walkAxis(leg.x, true);
            walkAxis(leg.y, false);
        }
    }
    void backTo(std::initializer_list<Leg> legs) { walk(legs); }

    // Presses Down until the wanted row is highlighted, then Enter.
    void choose(const std::string& wanted) {
        for (std::size_t i = 0; i <= g.rows().size() && g.label() != wanted; ++i)
            g.key(SDL_SCANCODE_DOWN);
        ASSERT_EQ(g.label(), wanted);
        g.key(SDL_SCANCODE_RETURN);
    }

    // --- the level run, shared ---
    template <typename Confirm, typename Next>
    void playIslandOne(Confirm confirmReward, Next nextLevel) {
        for (int level = 1; level <= 5; ++level) {
            ASSERT_EQ(g.state(), State::Playing) << level;
            ASSERT_EQ(g.levelNumber(), level);
            if (level == 5) {
                g.takeMapPiece();
                ASSERT_EQ(g.state(), State::MapPieceReward);
                g.skipAnimation();
                confirmReward();
                ASSERT_EQ(g.state(), State::Playing);
            }
            g.defeatEnemies();
            g.reachExit();
            ASSERT_EQ(g.state(), State::LevelComplete) << level;
            g.skipAnimation();
            if (level < 5) nextLevel();
        }
    }
    void expectIslandOneDone() {
        EXPECT_TRUE(g.progress().ownsMapPiece("map_bamboo_forest"));
        for (int level = 1; level <= 5; ++level)
            EXPECT_TRUE(g.progress().levelComplete("bamboo_forest", level)) << level;
    }
    void expectSurvivesRestart() {
        g.game.reset();
        GameTestAccess again{dir / "save.json"};
        EXPECT_EQ(again.state(), State::Hub);
        EXPECT_EQ(again.levelFur(), "jade");
        EXPECT_TRUE(again.progress().ownsMapPiece("map_bamboo_forest"));
    }
};

} // namespace

TEST_F(AdventureFlow, KeyboardOnly) {
    ASSERT_EQ(g.state(), State::Hub);
    g.progress().recordCoin("bamboo_forest", 1, 900, 50); // pocket money for the shop

    // Item Shop, on foot, from its western side.
    walk({{780.f, spawn.y}, {780.f, 360.f}});
    g.key(SDL_SCANCODE_E);
    ASSERT_EQ(g.state(), State::Shop);
    choose("Jade Fur");
    EXPECT_TRUE(g.progress().ownsCosmetic("jade"));
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Hub);
    backTo({{780.f, spawn.y}, {spawn.x, spawn.y}});

    // The Ancient Shrine, from the north.
    walk({{spawn.x, 470.f}});
    g.key(SDL_SCANCODE_E);
    ASSERT_EQ(g.state(), State::Ancient);
    g.key(SDL_SCANCODE_RETURN);
    ASSERT_EQ(g.state(), State::Hub);
    backTo({{spawn.x, spawn.y}});

    // The Colosseum, sealed for now.
    walk({{500.f, spawn.y}, {500.f, 250.f}});
    g.key(SDL_SCANCODE_E);
    ASSERT_EQ(g.state(), State::Colosseum);
    g.key(SDL_SCANCODE_ESCAPE);
    backTo({{500.f, spawn.y}, {spawn.x, spawn.y}});

    // Boat -> map -> level select -> Island 1.
    walk({{500.f, spawn.y}, {500.f, 350.f}, {140.f, 350.f}});
    g.key(SDL_SCANCODE_E);
    ASSERT_EQ(g.state(), State::Map);
    ASSERT_EQ(g.label(), kIsland);
    g.key(SDL_SCANCODE_RETURN);
    ASSERT_EQ(g.state(), State::LevelSelect);
    g.progress().markBossDefeated("bamboo_forest", 5);
    g.key(SDL_SCANCODE_RETURN);
    const auto enter = [&] { g.key(SDL_SCANCODE_RETURN); };
    playIslandOne(enter, enter);
    ASSERT_EQ(g.label(), "Return to HUB");
    g.key(SDL_SCANCODE_RETURN);
    ASSERT_EQ(g.state(), State::Hub);
    expectIslandOneDone();

    // Pause menu -> Inventory: wear the new fur.
    g.key(SDL_SCANCODE_ESCAPE);
    choose("Inventory");
    ASSERT_EQ(g.state(), State::Inventory);
    for (int tab = 0; tab < 5 && !g.hasRow("Default fur"); ++tab)
        g.key(SDL_SCANCODE_RIGHT); // to the skins tab
    choose("Jade Fur");
    EXPECT_EQ(g.levelFur(), "jade");
    g.key(SDL_SCANCODE_ESCAPE);

    // Settings and back, then New Game offered but declined.
    choose("Settings");
    ASSERT_EQ(g.state(), State::Settings);
    g.key(SDL_SCANCODE_ESCAPE);
    choose("New Game");
    ASSERT_EQ(g.state(), State::ConfirmNew);
    g.key(SDL_SCANCODE_RETURN); // Cancel is highlighted
    ASSERT_EQ(g.state(), State::Paused);
    expectIslandOneDone();
    choose("Quit");
    EXPECT_FALSE(g.running());
    g.save(); // run() does this on the way out
    expectSurvivesRestart();
}

TEST_F(AdventureFlow, MouseOnly) {
    ASSERT_EQ(g.state(), State::Hub);
    g.progress().recordCoin("bamboo_forest", 1, 900, 50);
    const auto use = [&](const char* place) {
        g.standAt(place);
        g.tick();
        g.move(GameTestAccess::hubPrompt());
        g.click(GameTestAccess::hubPrompt());
    };

    use("shop");
    ASSERT_EQ(g.state(), State::Shop);
    g.click("Jade Fur");
    EXPECT_TRUE(g.progress().ownsCosmetic("jade"));
    g.click("Back");
    for (const auto& [place, screen] : {std::pair{"ancient", State::Ancient},
                                        std::pair{"colosseum", State::Colosseum}}) {
        use(place);
        ASSERT_EQ(g.state(), screen) << place;
        g.click("Leave");
        ASSERT_EQ(g.state(), State::Hub) << place;
    }

    use("boat");
    ASSERT_EQ(g.state(), State::Map);
    g.click(kIsland);
    ASSERT_EQ(g.state(), State::LevelSelect);
    g.progress().markBossDefeated("bamboo_forest", 5);
    g.click("Level 01");
    playIslandOne([&] { g.click("Continue"); }, [&] { g.click("Next level"); });
    g.click("Return to HUB");
    ASSERT_EQ(g.state(), State::Hub);
    expectIslandOneDone();

    g.move(GameTestAccess::hubMenuButton());
    g.click(GameTestAccess::hubMenuButton());
    ASSERT_EQ(g.state(), State::Paused);
    g.click("Inventory");
    g.click("Skins");
    g.click("Jade Fur");
    EXPECT_EQ(g.levelFur(), "jade");
    g.click("Back");
    g.click("Settings");
    g.click("Back");
    g.click("New Game");
    g.click("Cancel");
    ASSERT_EQ(g.state(), State::Paused);
    expectIslandOneDone();
    g.click("Quit");
    EXPECT_FALSE(g.running());
    g.save();
    expectSurvivesRestart();
}

TEST_F(AdventureFlow, HubButtonsNeedThePressAndReleaseOnThemselves) {
    const SDL_FPoint button = GameTestAccess::hubMenuButton();
    g.button(button, true);
    g.button({320.f, 100.f}, false);
    EXPECT_EQ(g.state(), State::Hub) << "dragged off";
    g.button({320.f, 100.f}, true);
    g.button(button, false);
    EXPECT_EQ(g.state(), State::Hub) << "dragged on";
    g.button(button, true, SDL_BUTTON_RIGHT);
    g.button(button, false, SDL_BUTTON_RIGHT);
    EXPECT_EQ(g.state(), State::Hub);
    g.click(GameTestAccess::hubPrompt()); // nothing is in reach, so there is no prompt
    EXPECT_EQ(g.state(), State::Hub);
    g.click(button);
    EXPECT_EQ(g.state(), State::Paused);
}

TEST_F(AdventureFlow, TravellingFadesInButMenusOverTheWorldDoNot) {
    g.tick(30);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_FALSE(g.fading()) << "pause opens at once";
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_FALSE(g.fading());
    g.visit("boat");
    EXPECT_TRUE(g.fading());
    g.render();
    g.key(SDL_SCANCODE_RETURN); // input is never held back by the fade
    EXPECT_EQ(g.state(), State::LevelSelect);
    g.tick(30);
    EXPECT_FALSE(g.fading());
    g.key(SDL_SCANCODE_RETURN);
    ASSERT_EQ(g.state(), State::Playing);
    EXPECT_TRUE(g.fading());
}

TEST_F(AdventureFlow, EveryWindowShapeHitsTheRightRowInBothScalingModes) {
    const SDL_Point minimum = g.minimumWindow();
    EXPECT_EQ(minimum.x, 640);
    EXPECT_EQ(minimum.y, 360);
    const SDL_Point sizes[] = {{640, 360},   {800, 600},   {1280, 720}, {1280, 960},
                               {1366, 768},  {1920, 1080}, {2560, 1080}};
    for (const bool integer : {false, true}) {
        g.useIntegerScaling(integer);
        for (const SDL_Point size : sizes) {
            SCOPED_TRACE(std::to_string(size.x) + "x" + std::to_string(size.y) +
                         (integer ? " integer" : " fit"));
            g.resize(size.x, size.y);
            g.key(SDL_SCANCODE_ESCAPE);
            g.click("Settings");
            ASSERT_EQ(g.state(), State::Settings);
            g.click("Back");
            g.click("Continue");
            ASSERT_EQ(g.state(), State::Hub);
            g.render();
        }
    }
}

TEST_F(AdventureFlow, EveryPlaceOpensFromEverySideByKeyAndByClickingThePrompt) {
    const float half = hub::TopDownWalker::kHalfWidth, depth = hub::TopDownWalker::kDepth;
    for (const auto& [place, screen] :
         {std::pair{"colosseum", State::Colosseum}, std::pair{"shop", State::Shop},
          std::pair{"ancient", State::Ancient}, std::pair{"boat", State::Map}}) {
        const SDL_FRect a = g.landmark(place);
        const float cx = a.x + a.w * 0.5f, cy = a.y + a.h * 0.5f;
        std::vector<SDL_FPoint> sides{{cx, a.y}, {cx, a.y + a.h + depth}, {a.x + a.w + half, cy}};
        if (screen != State::Map) // open water lies west of the boat
            sides.push_back({a.x - half, cy});
        for (const SDL_FPoint side : sides) {
            SCOPED_TRACE(std::string(place) + " " + std::to_string(side.x) + "," +
                         std::to_string(side.y));
            g.standAt(side);
            g.tick();
            g.key(SDL_SCANCODE_E);
            ASSERT_EQ(g.state(), screen);
            g.key(SDL_SCANCODE_ESCAPE);
            ASSERT_EQ(g.state(), State::Hub);
            g.move(GameTestAccess::hubPrompt());
            g.click(GameTestAccess::hubPrompt());
            ASSERT_EQ(g.state(), screen);
            g.key(SDL_SCANCODE_ESCAPE);
            ASSERT_EQ(g.state(), State::Hub);
        }
    }
}
