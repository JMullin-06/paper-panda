#include "ui/SelectMenus.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

namespace pp {
namespace {

class SelectMenus : public ::testing::Test {
  protected:
    WorldDatabase db = WorldDatabase::load(test::assetPath("data/worlds.json"));
    ProgressState progress;

    // Level paths in the shipped data are relative to the game folder.
    static WorldDef shipped(WorldDef w) {
        w.levelPattern =
            (test::assetPath("").parent_path().parent_path() / w.levelPattern).string();
        return w;
    }
};

TEST_F(SelectMenus, OnlyTheNextIslandAsksForTheMapPiece) {
    const auto items = worldSelectItems(db, progress);
    ASSERT_EQ(items.size(), db.worlds().size());
    EXPECT_EQ(items[1].status, "MAP PIECE REQUIRED");
    EXPECT_FALSE(items[1].enabled);
    EXPECT_EQ(items[2].status, "LOCKED");
}

TEST_F(SelectMenus, ClaimingTheMapPieceMovesTheRequirementAlong) {
    progress.claimMapPiece("bamboo_forest", 5, "map_bamboo_forest");
    const auto items = worldSelectItems(db, progress);
    EXPECT_EQ(items[1].status, "COMING SOON"); // open, but it has no levels yet
    EXPECT_EQ(items[2].status, "MAP PIECE REQUIRED");
    EXPECT_EQ(items[3].status, "LOCKED");
}

TEST_F(SelectMenus, LevelSelectShowsFiveRowsAndMarksCompletedOnes) {
    const WorldDef bamboo = shipped(db.worlds().front());
    progress.markLevelComplete("bamboo_forest", 1);
    const auto items = levelSelectItems(bamboo, progress);
    ASSERT_EQ(items.size(), 5u);
    EXPECT_EQ(items[0].status, "DONE");
    EXPECT_EQ(items[1].status, "NEW");
    EXPECT_EQ(items[2].status, "LOCKED");
    EXPECT_EQ(items[4].label, "Level 05");
}

TEST_F(SelectMenus, ClaimingTheMapPieceMarksTheBossLevelDone) {
    progress.claimMapPiece("bamboo_forest", 5, "map_bamboo_forest");
    EXPECT_EQ(levelSelectItems(shipped(db.worlds().front()), progress)[4].status, "DONE");
}

} // namespace
} // namespace pp
