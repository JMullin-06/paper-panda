// System: the real Game screens, driven by the same SDL events a mouse and keyboard send.
#include "core/Game.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <string>

namespace pp {

struct GameTestAccess {
    using State = Game::State;

    explicit GameTestAccess(const std::filesystem::path& save) {
        std::filesystem::current_path(test::assetPath("").parent_path().parent_path());
        game = std::make_unique<Game>(save);
        tick(); // swallow the window's start-up events
    }

    // The game starts on the HUB island; the menu tests begin from the menu it opens.
    void openMenu() {
        key(SDL_SCANCODE_ESCAPE);
    }

    void tick(int n = 1) {
        for (int i = 0; i < n; ++i) {
            game->handleEvents();
            game->update(static_cast<float>(Game::kDt));
            game->input_.endTick();
        }
    }
    State state() const { return game->state_; }
    int selected() const { return game->menu_.selected(); }
    std::string label() const { return game->menu_.items()[static_cast<std::size_t>(selected())].label; }

    int row(const std::string& wanted) const {
        const auto& items = game->menu_.items();
        for (std::size_t i = 0; i < items.size(); ++i)
            if (items[i].label == wanted) return static_cast<int>(i);
        ADD_FAILURE() << "no row called " << wanted;
        return 0;
    }
    // Logical (640x360) centre of a row.
    SDL_FPoint at(const std::string& wanted) const {
        const SDL_FRect r = layoutMenu(game->menu_, game->menuFrame()).rowRect(row(wanted));
        return {r.x + 30.f, r.y + r.h * 0.5f};
    }

    // Logical -> window coordinates, following the letterbox.
    SDL_FPoint toWindow(SDL_FPoint p) const {
        int w = 0, h = 0;
        SDL_GetWindowSize(game->window_.get(), &w, &h);
        const float scale = std::min(w / 640.f, h / 360.f);
        return {p.x * scale + (w - 640.f * scale) * 0.5f, p.y * scale + (h - 360.f * scale) * 0.5f};
    }
    void resize(int w, int h) {
        SDL_SetWindowSize(game->window_.get(), w, h);
        SDL_SyncWindow(game->window_.get());
        tick(2);
    }
    void move(SDL_FPoint logical) {
        const SDL_FPoint p = toWindow(logical);
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.windowID = SDL_GetWindowID(game->window_.get());
        e.motion.x = p.x;
        e.motion.y = p.y;
        SDL_PushEvent(&e);
        tick();
    }
    void button(SDL_FPoint logical, bool down, Uint8 which = SDL_BUTTON_LEFT) {
        const SDL_FPoint p = toWindow(logical);
        SDL_Event e{};
        e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.windowID = SDL_GetWindowID(game->window_.get());
        e.button.button = which;
        e.button.down = down;
        e.button.x = p.x;
        e.button.y = p.y;
        SDL_PushEvent(&e);
        tick();
    }
    void click(SDL_FPoint p) {
        button(p, true);
        button(p, false);
    }
    void click(const char* wanted) {
        move(at(wanted));
        click(at(wanted));
    }
    void key(SDL_Scancode sc) {
        for (const bool down : {true, false}) {
            SDL_Event e{};
            e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            e.key.windowID = SDL_GetWindowID(game->window_.get());
            e.key.scancode = sc;
            e.key.down = down;
            SDL_PushEvent(&e);
            tick();
        }
    }

    SDL_FPoint hubFeet() const {
        return game->hub_->walker().feet();
    }
    void hold(SDL_Scancode sc, int ticks) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.windowID = SDL_GetWindowID(game->window_.get());
        e.key.scancode = sc;
        e.key.down = true;
        SDL_PushEvent(&e);
        tick(ticks);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        tick();
    }

    // --- shortcuts into level screens ---
    void startFirstLevel() {
        ASSERT_TRUE(game->startLevel(0, 1));
        tick(5);
    }
    void die() {
        game->deadTime_ = 0.f;
        game->openOverlay(State::Dead);
    }
    void finish() {
        game->introTime_ = 0.f;
        game->openOverlay(State::LevelComplete);
    }
    void skipAnimation() { tick(60); }
    float masterVolume() const { return game->settings_.masterVolume; }
    bool vsync() const { return game->settings_.vsync; }
    bool capturing() const { return game->capturing_; }

    std::unique_ptr<Game> game;
};

} // namespace pp

using namespace pp;
using State = GameTestAccess::State;

class MenuNavigation : public ::testing::Test {
  protected:
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    void SetUp() override {
        g.openMenu();
    }
};

class HubFlow : public ::testing::Test {
  protected:
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
};

TEST_F(HubFlow, TheGameStartsOnTheIslandAndEscTogglesTheMenu) {
    EXPECT_EQ(g.state(), State::Hub);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::MainMenu);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Hub);
}

TEST_F(HubFlow, YouKeepYourPlaceAcrossTheMenu) {
    const SDL_FPoint start = g.hubFeet();
    g.hold(SDL_SCANCODE_S, 20);
    const SDL_FPoint walked = g.hubFeet();
    EXPECT_GT(walked.y, start.y);
    g.key(SDL_SCANCODE_ESCAPE);
    g.hold(SDL_SCANCODE_S, 20); // frozen while the menu is up
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_FLOAT_EQ(g.hubFeet().y, walked.y);
}

TEST_F(MenuNavigation, HoverHighlightsAndLeftClickActivates) {
    g.move(g.at("Settings"));
    EXPECT_EQ(g.label(), "Settings");
    g.click(g.at("Settings"));
    EXPECT_EQ(g.state(), State::Settings);
}

TEST_F(MenuNavigation, ArrowsAndEnterWorkBeforeAndAfterTheMouse) {
    g.key(SDL_SCANCODE_DOWN);
    EXPECT_EQ(g.label(), "Inventory") << "from New Game";
    g.move(g.at("Settings"));
    g.key(SDL_SCANCODE_UP);
    EXPECT_EQ(g.label(), "Inventory");
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Inventory);
    g.click("Back");
    EXPECT_EQ(g.state(), State::MainMenu);
}

TEST_F(MenuNavigation, ALockedRowCannotBeActivated) {
    g.click("Continue"); // nothing to continue yet
    EXPECT_EQ(g.state(), State::MainMenu);
    EXPECT_EQ(g.label(), "Continue");
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::MainMenu);
}

TEST_F(MenuNavigation, ClicksOutsideAndRightClicksDoNothing) {
    g.click({20.f, 340.f});
    EXPECT_EQ(g.state(), State::MainMenu);
    const SDL_FPoint settings = g.at("Settings");
    g.button(settings, true, SDL_BUTTON_RIGHT);
    g.button(settings, false, SDL_BUTTON_RIGHT);
    EXPECT_EQ(g.state(), State::MainMenu);
    g.button(settings, true);
    g.button({20.f, 340.f}, false);
    EXPECT_EQ(g.state(), State::MainMenu) << "dragged off before releasing";
}

TEST_F(MenuNavigation, ANewScreenIgnoresTheRestingCursor) {
    g.click("Settings");
    EXPECT_EQ(g.selected(), 0) << "not whatever happens to sit under the cursor";
    g.tick(10);
    EXPECT_EQ(g.selected(), 0);
}

TEST_F(MenuNavigation, SettingsValuesChangeByClickAndByArrowKeys) {
    g.click("Settings");
    const float start = g.masterVolume();
    const SDL_FPoint row = g.at("Master volume");
    g.click({490.f, row.y}); // right half of "< 80% >"
    EXPECT_NEAR(g.masterVolume(), start + 0.1f, 1e-4f);
    g.click({445.f, row.y});
    EXPECT_NEAR(g.masterVolume(), start, 1e-4f);
    g.key(SDL_SCANCODE_LEFT);
    EXPECT_NEAR(g.masterVolume(), start - 0.1f, 1e-4f);
    const bool vsync = g.vsync();
    g.click("VSync");
    EXPECT_NE(g.vsync(), vsync);
    g.click("Back");
    EXPECT_EQ(g.state(), State::MainMenu);
}

TEST_F(MenuNavigation, AClickCancelsKeyCapture) {
    g.click("Settings");
    g.click("Controls");
    g.click("Jump");
    ASSERT_TRUE(g.capturing());
    g.click({20.f, 340.f});
    EXPECT_FALSE(g.capturing());
    EXPECT_EQ(g.state(), State::Controls);
}

TEST_F(MenuNavigation, ALetterboxedWindowStillHitsTheRightRow) {
    g.resize(1280, 960); // bars above and below
    g.click("Inventory");
    EXPECT_EQ(g.state(), State::Inventory);
}

TEST_F(MenuNavigation, TheMouseAloneCanReachALevelAndComeBack) {
    g.click("New Game");
    ASSERT_EQ(g.state(), State::WorldSelect);
    g.click("The Forgotten Bamboo Forest");
    ASSERT_EQ(g.state(), State::LevelSelect);
    g.click("Back");
    EXPECT_EQ(g.state(), State::WorldSelect);
    g.click("The Forgotten Bamboo Forest");
    g.click("Level 01");
    ASSERT_EQ(g.state(), State::Playing);
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Paused);
    g.click("Resume");
    EXPECT_EQ(g.state(), State::Playing);
    g.key(SDL_SCANCODE_ESCAPE);
    g.click("Quit to level select");
    EXPECT_EQ(g.state(), State::LevelSelect);
}

TEST_F(MenuNavigation, TheDeathScreenWaitsThenTakesEnterOrAClickButNotJump) {
    g.startFirstLevel();
    g.die();
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Dead) << "too soon";
    g.skipAnimation();
    g.key(SDL_SCANCODE_SPACE);
    EXPECT_EQ(g.state(), State::Dead) << "jump mashing must not respawn";
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Playing);

    g.die();
    g.skipAnimation();
    g.click("Level select");
    EXPECT_EQ(g.state(), State::LevelSelect);
}

TEST_F(MenuNavigation, LevelCompleteButtonsWorkWithTheMouse) {
    g.startFirstLevel();
    g.finish();
    g.skipAnimation();
    g.click("Next level");
    EXPECT_EQ(g.state(), State::Playing);
    g.finish();
    g.skipAnimation();
    g.click("Level select");
    EXPECT_EQ(g.state(), State::LevelSelect);
}
