// System: the Adventure Map as an inventory item and at the boat.
#include "GameTestAccess.hpp"

using namespace pp;
using State = GameTestAccess::State;

namespace {
constexpr const char* kMapRow = "Adventure Map - (1/8 Pieces Found)";

void openItems(GameTestAccess& g) {
    g.openMenu();
    g.click("Inventory");
    g.click("Items");
    ASSERT_EQ(g.state(), State::Inventory);
}
} // namespace

TEST(AdventureMap, OpensFromTheInventoryOnTheHubAndSails) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    openItems(g);
    g.click(kMapRow);
    ASSERT_EQ(g.state(), State::Map);
    EXPECT_EQ(g.theme(), ThemeId::Hub);
    g.key(SDL_SCANCODE_ESCAPE);
    ASSERT_EQ(g.state(), State::Inventory) << "back to where it was opened";
    EXPECT_EQ(g.label(), kMapRow);
    g.key(SDL_SCANCODE_RETURN);
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::LevelSelect);
}

TEST(AdventureMap, IsViewOnlyDuringALevelAndKeepsTheScenery) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    g.startFirstLevel();
    const bool scenery = g.hasBackdrop();
    openItems(g);
    g.click(kMapRow);
    ASSERT_EQ(g.state(), State::Map);
    g.key(SDL_SCANCODE_RETURN);
    EXPECT_EQ(g.state(), State::Map) << "no sailing by key";
    g.click("The Forgotten Bamboo Forest");
    EXPECT_EQ(g.state(), State::Map) << "nor by mouse";
    EXPECT_TRUE(g.inLevel());
    EXPECT_EQ(g.hasBackdrop(), scenery);
    g.click("Back");
    EXPECT_EQ(g.state(), State::Inventory);
    EXPECT_TRUE(g.inLevel());
}

TEST(AdventureMap, ANewPieceArrivesOnceAndIsStillThereAfterReloading) {
    test::TempDir dir;
    {
        GameTestAccess g{dir / "save.json"};
        g.progress().addMapPiece("map_sunken_temple");
        g.visit("boat");
        ASSERT_EQ(g.state(), State::Map);
        EXPECT_EQ(g.revealing(), 1u);
        EXPECT_LT(g.revealProgress(), 0.5f);
        g.tick(90);
        EXPECT_FLOAT_EQ(g.revealProgress(), 1.f);
        g.save();
    }
    GameTestAccess g{dir / "save.json"};
    EXPECT_TRUE(g.progress().ownsMapPiece("map_sunken_temple"));
    g.visit("boat");
    EXPECT_EQ(g.revealing(), 0u) << "already seen in an earlier session";
}

TEST(AdventureMap, ANewGameHoldsOnlyTheFirstIslandsPieceAndItIsNotProgress) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    EXPECT_EQ(g.progress().mapPieces(), std::set<std::string>{"map_bamboo_forest"});
    EXPECT_FALSE(g.progress().hasProgress());
    g.visit("boat");
    EXPECT_EQ(g.revealing(), 0u) << "held from the start, so it does not fly in";
}

TEST(AdventureMap, ASaveThatAlreadyBeatTheFirstBossGetsTheNextPiece) {
    test::TempDir dir;
    // What a save held before the boss dropped the next island's piece.
    dir.write("save.json", R"({"version":2,"progress":{"mapPieces":["map_bamboo_forest"],
                              "levels":{}}})");
    SaveData old = SaveFile(dir / "save.json").load().data;
    old.progress.markLevelComplete("bamboo_forest", 5);
    SaveFile(dir / "save.json").save(old);
    GameTestAccess g{dir / "save.json"};
    EXPECT_TRUE(g.progress().ownsMapPiece("map_sunken_temple"));
    EXPECT_FALSE(g.progress().ownsMapPiece("map_frozen_peaks"));
}

TEST(AdventureMap, DebugKeyGrantsPiecesOnlyInDebugBuilds) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    g.key(SDL_SCANCODE_F9);
#ifdef PP_DEV_TOOLS
    EXPECT_EQ(g.progress().mapPieces().size(), 2u);
    for (int i = 0; i < 10; ++i)
        g.key(SDL_SCANCODE_F9);
    EXPECT_EQ(g.progress().mapPieces().size(), 8u);
#else
    EXPECT_EQ(g.progress().mapPieces().size(), 1u);
#endif
}
