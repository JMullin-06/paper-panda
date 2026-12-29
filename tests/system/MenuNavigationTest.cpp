// System: the real Game screens, driven by the same SDL events a mouse and keyboard send.
#include "GameTestAccess.hpp"
#include "ui/screens/PandaPreview.hpp"

#include <stb_image.h>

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
    g.progress().addMapPiece("map_sunken_temple");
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
    EXPECT_EQ(saved.progress.mapPieces(), std::set<std::string>{"map_bamboo_forest"});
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

// The desktop loop and the browser's frame callback both stop on tick()'s answer.
TEST_F(HubFlow, TickAsksForMoreFramesUntilThePlayerQuits) {
    EXPECT_TRUE(g.game->tick());
    g.openMenu();
    g.click("Quit");
    EXPECT_FALSE(g.game->tick());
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
    g.key(SDL_SCANCODE_UP); // island 2 lies north of island 1, around the HUB
    EXPECT_EQ(g.label(), "The Sunken Temple");
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Map) << "locked";
    g.click("The Sunken Temple");
    EXPECT_EQ(g.state(), State::Map) << "locked to the mouse too";
    g.key(SDL_SCANCODE_S); // the bound movement keys steer too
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
    EXPECT_TRUE(g.progress().ownsMapPiece("map_sunken_temple"));
    g.click("Return to HUB");
    EXPECT_EQ(g.state(), State::Hub);
    g.visit("boat");
    g.click("The Forgotten Bamboo Forest");
    EXPECT_EQ(g.rows()[4].status, "DONE");
}

TEST_F(HubFlow, TheInventoryTabsWorkWithKeysAndMouse) {
    g.progress().abilities().unlock("sword");
    g.progress().abilities().unlock("boomerang");
    g.openMenu();
    g.click("Inventory");
    ASSERT_EQ(g.state(), State::Inventory);
    EXPECT_EQ(g.label(), "Sword");
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "Boomerang");
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "Default fur") << "the empty magic tab is skipped";
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "Adventure Map - (1/8 Pieces Found)");
    g.key(SDL_SCANCODE_RIGHT);
    EXPECT_EQ(g.label(), "Sword") << "it wraps";
    g.click("Skins");
    EXPECT_EQ(g.label(), "Default fur");
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Paused);
}

TEST_F(HubFlow, ANewInventoryShowsOnlyWhatIsUnlocked) {
    g.openMenu();
    g.click("Inventory");
    for (const char* hidden : {"Melee", "Ranged", "Magic", "Sword", "Jade Fur", "Jade Charm"})
        EXPECT_FALSE(g.hasRow(hidden)) << hidden;
    EXPECT_EQ(g.label(), "Default fur");
    g.key(SDL_SCANCODE_ESCAPE);
    g.progress().addRelic("jade_charm");
    g.click("Inventory");
    g.click("Items");
    EXPECT_EQ(g.label(), "Adventure Map - (1/8 Pieces Found)"); // owned from the start
    EXPECT_TRUE(g.hasRow("Jade Charm"));
    EXPECT_FALSE(g.hasRow("Jump boots"));
    EXPECT_FALSE(g.hasRow("Heart containers"));
}

TEST_F(HubFlow, TheShopHasFiveSectionsForKeysAndMouseAtAnyWindowShape) {
    for (const auto& [w, h] : {std::pair{640, 360}, {1280, 960}, {1500, 640}}) {
        g.resize(w, h);
        g.visit("shop");
        ASSERT_EQ(g.state(), State::Shop);
        EXPECT_EQ(g.label(), "Default fur");
        for (const char* first :
             {"Sharpened Edge", "Weighted Boomerang", "Back", "Back", "Default fur"}) {
            g.key(SDL_SCANCODE_RIGHT);
            EXPECT_EQ(g.label(), first) << w << 'x' << h;
        }
        g.click("Range");
        EXPECT_EQ(g.label(), "Weighted Boomerang") << w << 'x' << h;
        g.click("Skins");
        g.key(SDL_SCANCODE_DOWN);
        EXPECT_EQ(g.label(), "Moonlit Fur");
        g.click("Back");
        EXPECT_EQ(g.state(), State::Hub) << w << 'x' << h;
    }
}

TEST_F(HubFlow, ShopUpgradesSellUntilMaxedAndTakeNoMoreCoins) {
    g.progress().recordCoin("bamboo_forest", 1, 1, 100);
    g.visit("shop");
    g.click("Melee");
    for (int level = 0; level < 3; ++level)
        g.click("Sharpened Edge");
    EXPECT_EQ(g.progress().upgradeLevel("sword_edge"), 3);
    EXPECT_EQ(g.progress().coins(), 35);
    EXPECT_EQ(g.rows()[0].status, "Lv 3/3 OWNED");
    g.click("Sharpened Edge");
    EXPECT_EQ(g.progress().coins(), 35);
    EXPECT_EQ(SaveFile(dir / "save.json").load().data.progress.upgradeLevel("sword_edge"), 3);
}

// The preview's pixels, not just its data: the highlighted fur is the one drawn.
TEST_F(HubFlow, TheShopPreviewFollowsTheHighlightedSkin) {
    g.visit("shop");
    const auto capture = [&](const char* name) {
        g.skipAnimation();
        const auto path = dir / name;
        g.frame(path);
        int w = 0, h = 0, comp = 0;
        unsigned char* px = stbi_load(path.string().c_str(), &w, &h, &comp, 4);
        std::vector<unsigned char> box;
        EXPECT_NE(px, nullptr);
        if (!px)
            return box;
        const SDL_FRect at = screens::kShopPreview;
        for (int y = static_cast<int>(at.y) + 2; y < static_cast<int>(at.y) + 100; ++y) {
            const unsigned char* row = px + (y * w + static_cast<int>(at.x) + 2) * 4;
            box.insert(box.end(), row, row + (static_cast<int>(at.w) - 4) * 4);
        }
        stbi_image_free(px);
        return box;
    };
    const auto plain = capture("a.png");
    g.key(SDL_SCANCODE_DOWN);
    const auto moonlit = capture("b.png");
    EXPECT_NE(plain, moonlit);
    EXPECT_EQ(g.levelFur(), "") << "looking is not wearing";
    g.key(SDL_SCANCODE_UP);
    EXPECT_EQ(capture("c.png"), plain);
}

TEST_F(HubFlow, ThePreviewPandaSitsInTheMiddleOfItsBox) {
    const SpriteSheet& sheet = g.panda();
    for (const SDL_FRect box : {screens::kInventoryPreview, screens::kShopPreview}) {
        const SDL_FPoint at = screens::previewOrigin(sheet, box);
        const float s = screens::kPreviewScale;
        const float left = at.x + sheet.frameW * (1.f - s) * 0.5f + sheet.content.x * s;
        const float top = at.y + sheet.frameH * (1.f - s) + sheet.content.y * s;
        EXPECT_NEAR(left + sheet.content.w * s * 0.5f, box.x + box.w * 0.5f, 1.f);
        EXPECT_NEAR(top + sheet.content.h * s * 0.5f, box.y + box.h * 0.5f, 1.f);
    }
}

TEST_F(HubFlow, AnEquippedSkinSurvivesARestartAndALockedOneIsNotListed) {
    g.progress().addCosmetic("jade");
    g.openMenu();
    g.click("Inventory");
    g.click("Skins");
    EXPECT_FALSE(g.hasRow("Golden Fur")) << "not bought";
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
