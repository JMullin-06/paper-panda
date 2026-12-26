// Unit: what the Colosseum and the Ancient show.
#include "ui/screens/PlaceScreens.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

using namespace pp;

TEST(PlaceScreens, TheColosseumOpensAfterTheSecondIsland) {
    const WorldDatabase worlds = WorldDatabase::load(test::assetPath("data/worlds.json"));
    ProgressState progress;
    progress.addMapPiece(worlds.worlds()[0].mapPiece);
    EXPECT_FALSE(screens::colosseumOpen(progress, worlds));
    progress.addMapPiece(worlds.worlds()[1].mapPiece);
    EXPECT_TRUE(screens::colosseumOpen(progress, worlds));
}

TEST(PlaceScreens, TheAncientShowsTheBalanceAndTheCollection) {
    ProgressState progress;
    progress.addRelic("jade_charm");
    progress.addRelic("master_seal");
    ASSERT_TRUE(progress.spendRelics(1));
    const auto lines = screens::ancientLines(progress, 3);
    EXPECT_EQ(lines[0], "Relics to offer: 1");
    EXPECT_EQ(lines[1], "Relics found: 2/3");
}
