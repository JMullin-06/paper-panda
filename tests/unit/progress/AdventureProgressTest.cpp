// Eight islands, the relic balance, and saves from earlier versions.
#include "progress/ProgressState.hpp"
#include "save/SaveFile.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

namespace pp {
namespace {

TEST(AdventureProgress, EightIslandsUnlockOneMapPieceAtATime) {
    const WorldDatabase db = WorldDatabase::load(test::assetPath("data/worlds.json"));
    const ItemDatabase items = ItemDatabase::load(test::assetPath("data/items.json"));
    ASSERT_EQ(db.worlds().size(), 8u);
    ProgressState progress;
    for (std::size_t i = 0; i + 1 < db.worlds().size(); ++i) {
        const std::string piece = ProgressState::bossMapPiece(db, i);
        ASSERT_NE(items.mapPiece(piece), nullptr) << piece;
        EXPECT_FALSE(progress.worldUnlocked(db, i + 1)) << i;
        progress.addMapPiece(piece);
        EXPECT_TRUE(progress.worldUnlocked(db, i + 1)) << i;
    }
}

TEST(AdventureProgress, RelicsAreKeptWhileTheirBalanceIsSpent) {
    ProgressState progress;
    progress.addRelic("jade_charm");
    progress.addRelic("master_seal");
    EXPECT_FALSE(progress.spendRelics(3));
    EXPECT_TRUE(progress.spendRelics(1));
    EXPECT_EQ(progress.relicBalance(), 1);
    EXPECT_EQ(progress.relics().size(), 2u);
}

TEST(AdventureProgress, CurrenciesSurviveASaveAndOlderSavesLoadWithNothingSpent) {
    test::TempDir dir;
    SaveFile file(dir / "save.json");
    SaveData data;
    data.progress.restoreCoins(42);
    data.progress.addRelic("jade_charm");
    data.progress.spendRelics(1);
    file.save(data);
    SaveData loaded = file.load().data;
    EXPECT_EQ(loaded.progress.coins(), 42);
    EXPECT_EQ(loaded.progress.relicsSpent(), 1);

    dir.write("save.json", R"({"version":2,"progress":{"coins":7,"relics":["jade_charm"],
                              "mapPieces":["map_bamboo_forest"]}})");
    loaded = file.load().data;
    EXPECT_EQ(loaded.progress.coins(), 7);
    EXPECT_EQ(loaded.progress.relicBalance(), 1);
    EXPECT_TRUE(loaded.progress.ownsMapPiece("map_bamboo_forest"));

    dir.write("save.json", R"({"version":1,"progress":{"coins":5,"relics":["jade_charm"]}})");
    loaded = file.load().data;
    EXPECT_EQ(loaded.progress.coins(), 5);
    EXPECT_EQ(loaded.progress.relicBalance(), 1);
}

} // namespace
} // namespace pp
