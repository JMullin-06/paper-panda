// System: the real Game screens, driven by the same SDL events a mouse and keyboard send.
#include "core/Game.hpp"

#include "TestSupport.hpp"
#include "ui/screens/LevelSelectScreen.hpp"
#include "ui/screens/MapScreen.hpp"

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
        if (state() == State::Map) {
            const SDL_FRect a = screens::mapHitRects(game->worlds_)[static_cast<std::size_t>(row(wanted))];
            return {a.x + a.w * 0.5f, a.y + a.h * 0.5f};
        }
        if (state() == State::Inventory) {
            const int entries = static_cast<int>(game->menu_.items().size()) - 1 - screens::kInvTabs;
            const SDL_FRect a =
                screens::inventoryHitRects(entries, selected())[static_cast<std::size_t>(row(wanted))];
            return {a.x + a.w * 0.5f, a.y + a.h * 0.5f};
        }
        if (state() == State::LevelSelect) {
            const int count = static_cast<int>(game->menu_.items().size()) - 1;
            const SDL_FRect a = screens::levelHitRects(count)[static_cast<std::size_t>(row(wanted))];
            return {a.x + a.w * 0.5f, a.y + a.h * 0.5f};
        }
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
    // Stands the panda at a place's destination point.
    void standAt(const char* place) {
        const auto at = game->hub_->destination(place);
        ASSERT_TRUE(at) << place;
        game->hub_->walker().teleport(*at);
    }
    void visit(const char* place) {
        standAt(place);
        key(SDL_SCANCODE_E);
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
    // Some exits stay shut until the level's enemies are gone.
    void defeatEnemies() {
        std::uint32_t attack = 1000;
        for (Enemy& e : game->session_->enemies()) e.takeHit({10000, {0.f, 0.f}, ++attack});
        tick(3);
    }
    // Puts the panda on the open exit, or on the waiting map piece.
    void reachExit() {
        const auto exit = game->session_->level().exitRect();
        ASSERT_TRUE(exit);
        game->session_->player().teleportToFeet({exit->x + exit->w * 0.5f, exit->y + exit->h});
        tick(3);
    }
    void takeMapPiece() {
        tick(120); // it has to drop and settle first
        const auto at = game->session_->mapPiecePosition();
        ASSERT_TRUE(at);
        game->session_->player().teleportToFeet(*at);
        tick(3);
    }
    int levelNumber() const { return game->levelNumber_; }
    std::string levelFur() const { return game->progress_.equippedCosmetic(); }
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
    bool running() const { return game->running_; }
    const std::vector<MenuItem>& rows() const { return game->menu_.items(); }
    bool inLevel() const { return game->session_ != nullptr; }
    ProgressState& progress() { return game->progress_; }
    Settings& settings() { return game->settings_; }
    InputManager& input() { return game->input_; }
    void save() { game->saveGame(); }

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

TEST_F(HubFlow, TheGameStartsOnTheIslandAndEscTogglesThePauseMenu) {
    EXPECT_EQ(g.state(), State::Hub);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Paused);
    EXPECT_EQ(g.label(), "Continue");
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Hub);
    g.openMenu();
    g.click("Continue");
    EXPECT_EQ(g.state(), State::Hub);
}

TEST_F(HubFlow, EveryScreenEscapesBackToTheIsland) {
    g.openMenu();
    for (const char* row : {"New Game", "Inventory", "Settings"}) {
        g.click(row);
        ASSERT_NE(g.state(), State::Paused) << row;
        g.key(SDL_SCANCODE_ESCAPE);
        EXPECT_EQ(g.state(), State::Paused) << row;
    }
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Hub);
}

TEST_F(HubFlow, SubScreensReturnToTheRowTheyCameFrom) {
    g.openMenu();
    for (const char* row : {"Inventory", "Settings"}) {
        g.click(row);
        g.click("Back");
        ASSERT_EQ(g.state(), State::Paused);
        EXPECT_EQ(g.label(), row);
    }
}

TEST_F(HubFlow, NewGameAsksFirstAndCancelChangesNothing) {
    g.progress().markLevelComplete("bamboo_forest", 1);
    g.openMenu();
    g.click("New Game");
    ASSERT_EQ(g.state(), State::ConfirmNew);
    EXPECT_EQ(g.label(), "Cancel") << "the safe choice is highlighted";
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Paused);
    EXPECT_EQ(g.label(), "New Game");
    EXPECT_TRUE(g.progress().levelComplete("bamboo_forest", 1));
}

TEST_F(HubFlow, ConfirmingNewGameResetsProgressButKeepsSettingsAndKeys) {
    const SDL_FPoint spawn = g.hubFeet();
    g.hold(SDL_SCANCODE_S, 20);
    g.progress().markLevelComplete("bamboo_forest", 1);
    g.progress().recordCoin("bamboo_forest", 1, 7, 5);
    g.progress().addRelic("jade_charm");
    g.progress().addMapPiece("map_bamboo_forest");
    g.progress().addCosmetic("jade");
    g.settings().masterVolume = 0.3f;
    g.input().rebind(Action::Jump, Binding::key(SDL_SCANCODE_K));
    g.save();

    g.openMenu();
    g.click("New Game");
    g.click("Confirm");

    EXPECT_EQ(g.state(), State::Hub);
    EXPECT_FALSE(g.progress().hasProgress());
    EXPECT_TRUE(g.progress().relics().empty());
    EXPECT_TRUE(g.progress().cosmetics().empty());
    EXPECT_FLOAT_EQ(g.hubFeet().y, spawn.y);
    const auto saved = SaveFile(dir / "save.json").load().data;
    EXPECT_EQ(saved.progress.coins(), 0);
    EXPECT_TRUE(saved.progress.mapPieces().empty());
    EXPECT_FLOAT_EQ(saved.settings.masterVolume, 0.3f);
    EXPECT_EQ(g.input().bindings(Action::Jump), std::vector<Binding>{Binding::key(SDL_SCANCODE_K)});
    const auto old = SaveFile(dir / "save.before-new-game.json").load().data;
    EXPECT_EQ(old.progress.coins(), 5) << "the old adventure is kept aside";
}

TEST_F(HubFlow, PausingALevelCanReturnToTheIsland) {
    g.startFirstLevel();
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Paused);
    g.click("Settings");
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Paused);
    EXPECT_TRUE(g.inLevel()) << "still over the level";
    g.click("Return to HUB");
    EXPECT_EQ(g.state(), State::Hub);
    EXPECT_FALSE(g.inLevel());
}

TEST_F(HubFlow, QuitEndsTheGame) {
    g.openMenu();
    g.click("Quit");
    EXPECT_FALSE(g.running());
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
    EXPECT_EQ(g.label(), "New Game") << "from Continue";
    g.key(SDL_SCANCODE_DOWN);
    g.move(g.at("Settings"));
    g.key(SDL_SCANCODE_UP);
    EXPECT_EQ(g.label(), "Inventory");
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Inventory);
    g.click("Back");
    EXPECT_EQ(g.state(), State::Paused);
}

TEST_F(MenuNavigation, ALockedRowCannotBeActivated) {
    g.key(SDL_SCANCODE_ESCAPE); // close the pause menu
    g.visit("boat");
    g.click("The Forgotten Bamboo Forest");
    g.click("Level 02"); // locked until level 1 is done
    EXPECT_EQ(g.state(), State::LevelSelect);
    EXPECT_EQ(g.label(), "Level 02");
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::LevelSelect);
}

TEST_F(MenuNavigation, ClicksOutsideAndRightClicksDoNothing) {
    g.click({20.f, 340.f});
    EXPECT_EQ(g.state(), State::Paused);
    const SDL_FPoint settings = g.at("Settings");
    g.button(settings, true, SDL_BUTTON_RIGHT);
    g.button(settings, false, SDL_BUTTON_RIGHT);
    EXPECT_EQ(g.state(), State::Paused);
    g.button(settings, true);
    g.button({20.f, 340.f}, false);
    EXPECT_EQ(g.state(), State::Paused) << "dragged off before releasing";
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
    EXPECT_EQ(g.state(), State::Paused);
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
    g.key(SDL_SCANCODE_ESCAPE);
    g.visit("boat");
    ASSERT_EQ(g.state(), State::Map);
    g.click("The Forgotten Bamboo Forest");
    ASSERT_EQ(g.state(), State::LevelSelect);
    g.click("Back");
    EXPECT_EQ(g.state(), State::Map);
    g.click("The Forgotten Bamboo Forest");
    g.click("Level 01");
    ASSERT_EQ(g.state(), State::Playing);
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Paused);
    g.click("Resume");
    EXPECT_EQ(g.state(), State::Playing);
    g.key(SDL_SCANCODE_ESCAPE);
    g.click("Return to HUB");
    EXPECT_EQ(g.state(), State::Hub);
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
    g.click("Return to HUB");
    EXPECT_EQ(g.state(), State::Hub);
    EXPECT_FALSE(g.inLevel());
}

TEST_F(HubFlow, TheInteractKeyDoesNothingInTheOpen) {
    g.key(SDL_SCANCODE_E);
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Hub);
}

TEST_F(HubFlow, EachPlaceOpensItsOwnScreenAndClosesBackToTheIsland) {
    const std::pair<const char*, State> places[] = {{"colosseum", State::Colosseum},
                                                    {"shop", State::Shop},
                                                    {"ancient", State::Ancient},
                                                    {"boat", State::Map}};
    for (const auto& [name, screen] : places) {
        g.visit(name);
        ASSERT_EQ(g.state(), screen) << name;
        g.key(SDL_SCANCODE_ESCAPE);
        EXPECT_EQ(g.state(), State::Hub) << name << " by Esc";
        g.visit(name);
        g.click(screen == State::Colosseum || screen == State::Ancient ? "Leave" : "Back");
        EXPECT_EQ(g.state(), State::Hub) << name << " by mouse";
    }
}

TEST_F(HubFlow, TheShopSellsForCoinsAndSavesThePurchase) {
    g.progress().recordCoin("bamboo_forest", 1, 1, 50);
    g.visit("shop");
    g.click("Jade Fur");
    EXPECT_TRUE(g.progress().ownsCosmetic("jade"));
    EXPECT_EQ(g.progress().coins(), 38);
    EXPECT_EQ(SaveFile(dir / "save.json").load().data.progress.coins(), 38);
}

TEST_F(HubFlow, TheInventoryNoLongerSellsThings) {
    g.openMenu();
    g.click("Inventory");
    for (const MenuItem& item : g.rows()) EXPECT_NE(item.label, "Coin shop");
}

TEST_F(HubFlow, ArrowsSailTheMapAndLockedIslandsCanBeReadButNotEntered) {
    g.visit("boat");
    ASSERT_EQ(g.state(), State::Map);
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "The Sunken Temple");
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Map) << "locked";
    g.click("The Sunken Temple");
    EXPECT_EQ(g.state(), State::Map) << "locked to the mouse too";
    g.key(SDL_SCANCODE_A);
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::LevelSelect);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Map);
    EXPECT_EQ(g.label(), "The Forgotten Bamboo Forest");
}

// Boat -> map -> level select -> all five levels -> map piece -> HUB. The fights and the
// platforming are skipped by teleporting; the boss counts as already beaten.
TEST_F(HubFlow, IslandOnePlaysFromTheBoatToTheMapPieceAndBack) {
    g.visit("boat");
    g.click("The Forgotten Bamboo Forest");
    ASSERT_EQ(g.state(), State::LevelSelect);
    g.progress().markBossDefeated("bamboo_forest", 5);
    g.click("Level 01");
    for (int level = 1; level <= 5; ++level) {
        ASSERT_EQ(g.state(), State::Playing) << level;
        ASSERT_EQ(g.levelNumber(), level);
        if (level == 5) {
            g.takeMapPiece();
            ASSERT_EQ(g.state(), State::MapPieceReward);
            g.skipAnimation();
            g.key(SDL_SCANCODE_RETURN);
            ASSERT_EQ(g.state(), State::Playing);
        }
        g.defeatEnemies();
        g.reachExit();
        ASSERT_EQ(g.state(), State::LevelComplete) << level;
        g.skipAnimation();
        if (level < 5) g.click("Next level");
    }
    EXPECT_TRUE(g.progress().ownsMapPiece("map_bamboo_forest"));
    g.click("Return to HUB");
    EXPECT_EQ(g.state(), State::Hub);
    g.visit("boat");
    g.click("The Forgotten Bamboo Forest");
    EXPECT_EQ(g.rows()[4].status, "DONE");
}

TEST_F(HubFlow, TheInventoryTabsWorkWithKeysAndMouse) {
    g.openMenu();
    g.click("Inventory");
    ASSERT_EQ(g.state(), State::Inventory);
    EXPECT_EQ(g.label(), "Sword");
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "Boomerang");
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "Back") << "magic starts empty";
    g.click("Skins");
    EXPECT_EQ(g.label(), "Default fur");
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Paused);
}

TEST_F(HubFlow, AnEquippedSkinSurvivesARestartAndALockedOneCannotBeWorn) {
    g.progress().addCosmetic("jade");
    g.openMenu();
    g.click("Inventory");
    g.click("Skins");
    g.click("Golden Fur");
    EXPECT_EQ(g.levelFur(), "") << "not bought";
    g.click("Jade Fur");
    EXPECT_EQ(g.levelFur(), "jade");
    g.game.reset();
    GameTestAccess again{dir / "save.json"};
    EXPECT_EQ(again.levelFur(), "jade");
}

TEST_F(HubFlow, EquippingFromAPausedLevelAppliesAndReturnsToTheLevel) {
    g.progress().addCosmetic("jade");
    g.startFirstLevel();
    g.key(SDL_SCANCODE_ESCAPE);
    g.click("Inventory");
    g.click("Skins");
    g.click("Jade Fur");
    EXPECT_EQ(g.levelFur(), "jade");
    g.click("Back");
    ASSERT_EQ(g.state(), State::Paused);
    g.click("Resume");
    EXPECT_EQ(g.state(), State::Playing);
    EXPECT_TRUE(g.inLevel());
}
