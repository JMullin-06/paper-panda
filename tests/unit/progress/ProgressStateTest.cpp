#include "progress/ProgressState.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>
#include <ostream>

using namespace pp;

namespace {
WorldDef world(const std::string& id, int levels) {
    WorldDef w;
    w.id = id;
    w.levelCount = levels;
    w.levelPattern = "x/{NN}.tmj";
    return w;
}
} // namespace

TEST(ProgressState, LevelKeyIsZeroPaddedToTwoDigits) {
    EXPECT_EQ(ProgressState::levelKey("bamboo_forest", 1), "bamboo_forest/01");
    EXPECT_EQ(ProgressState::levelKey("bamboo_forest", 12), "bamboo_forest/12");
    EXPECT_EQ(ProgressState::levelKey("w", 123), "w/123");  // wider than the pad: not truncated
}

TEST(ProgressState, FreshStateHasNoProgress) {
    const ProgressState p;
    EXPECT_FALSE(p.hasProgress());
    EXPECT_EQ(p.coins(), 0);
    EXPECT_EQ(p.heartCount(), 0);
    EXPECT_FALSE(p.lastPlayed().has_value());
    EXPECT_FALSE(p.levelComplete("w", 1));
}

// ---- Completion & checkpoint -------------------------------------------------------------

TEST(ProgressState, CompletingALevelClearsItsCheckpoint) {
    ProgressState p;
    p.setCheckpoint("w", 3, 77);
    ASSERT_EQ(p.levelProgress("w", 3).checkpoint, 77);
    p.markLevelComplete("w", 3);
    EXPECT_TRUE(p.levelComplete("w", 3));
    EXPECT_EQ(p.levelProgress("w", 3).checkpoint, -1);
}

TEST(ProgressState, CompletionIsPerLevelAndPerWorld) {
    ProgressState p;
    p.markLevelComplete("a", 2);
    EXPECT_TRUE(p.levelComplete("a", 2));
    EXPECT_FALSE(p.levelComplete("a", 1));
    EXPECT_FALSE(p.levelComplete("a", 3));
    EXPECT_FALSE(p.levelComplete("b", 2));
}

TEST(ProgressState, CompletedCountOnlyCountsLevelsWithinTheWorldsLevelCount) {
    ProgressState p;
    const WorldDef w = world("a", 3);
    p.markLevelComplete("a", 1);
    p.markLevelComplete("a", 3);
    p.markLevelComplete("a", 4);  // beyond levelCount: ignored
    p.markLevelComplete("b", 2);  // other world: ignored
    EXPECT_EQ(p.completedCount(w), 2);
}

// ---- Unlock rules (branch + boundary) ----------------------------------------------------

TEST(ProgressState, LevelOneIsAlwaysUnlockedAndLaterLevelsNeedThePreviousOne) {
    ProgressState p;
    const WorldDef w = world("a", 12);
    EXPECT_TRUE(p.levelUnlocked(w, 1));
    EXPECT_TRUE(p.levelUnlocked(w, 0));   // <= 1 branch
    EXPECT_TRUE(p.levelUnlocked(w, -3));
    EXPECT_FALSE(p.levelUnlocked(w, 2));
    p.markLevelComplete("a", 1);
    EXPECT_TRUE(p.levelUnlocked(w, 2));
    EXPECT_FALSE(p.levelUnlocked(w, 3));  // completing 1 does not open 3
}

TEST(ProgressState, DebugUnlockAllOpensEverything) {
    ProgressState p;
    p.debugUnlockAll = true;
    EXPECT_TRUE(p.levelUnlocked(world("a", 12), 12));
}

class WorldUnlock : public ::testing::Test {
  protected:
    void SetUp() override {
        file = dir.write("worlds.json", R"({"worlds":[
          {"id":"a","name":"A","levelCount":2,"levelPattern":"a/{NN}.tmj"},
          {"id":"b","name":"B","levelCount":2,"levelPattern":"b/{NN}.tmj"},
          {"id":"c","name":"C","levelCount":2,"levelPattern":"c/{NN}.tmj"}]})");
        db = WorldDatabase::load(file);
    }
    test::TempDir dir;
    std::filesystem::path file;
    WorldDatabase db;
    ProgressState p;
};

TEST_F(WorldUnlock, FirstWorldIsAlwaysOpen) { EXPECT_TRUE(p.worldUnlocked(db, 0)); }

TEST_F(WorldUnlock, NextWorldOpensOnlyWhenThePreviousWorldsFinalLevelIsComplete) {
    EXPECT_FALSE(p.worldUnlocked(db, 1));
    p.markLevelComplete("a", 1);              // not the boss level yet
    EXPECT_FALSE(p.worldUnlocked(db, 1));
    p.markLevelComplete("a", 2);              // boss level
    EXPECT_TRUE(p.worldUnlocked(db, 1));
    EXPECT_FALSE(p.worldUnlocked(db, 2));     // world c still needs world b
}

TEST_F(WorldUnlock, DebugUnlockAllBypassesTheRule) {
    p.debugUnlockAll = true;
    EXPECT_TRUE(p.worldUnlocked(db, 2));
}

TEST_F(WorldUnlock, OutOfRangeIndexThrowsRatherThanReadingGarbage) {
    EXPECT_THROW((void)p.worldUnlocked(db, 99), std::out_of_range);
}

// ---- Discoveries: "first time only" semantics -----------------------------------------------

TEST(ProgressState, RecordCoinPaysOnlyTheFirstTimePerObject) {
    ProgressState p;
    EXPECT_TRUE(p.recordCoin("w", 1, 10, 5));
    EXPECT_FALSE(p.recordCoin("w", 1, 10, 5));  // duplicate: no second payout
    EXPECT_TRUE(p.recordCoin("w", 1, 11, 1));
    EXPECT_EQ(p.coins(), 6);
    EXPECT_TRUE(p.recordCoin("w", 2, 10, 2));   // same object id, different level: distinct
    EXPECT_EQ(p.coins(), 8);
}

TEST(ProgressState, SecretsWallsAndHeartsAreFirstTimeOnly) {
    ProgressState p;
    EXPECT_TRUE(p.recordSecret("w", 1, 4));
    EXPECT_FALSE(p.recordSecret("w", 1, 4));
    EXPECT_TRUE(p.recordBrokenWall("w", 1, 4));  // separate namespace from secrets
    EXPECT_FALSE(p.recordBrokenWall("w", 1, 4));
    EXPECT_TRUE(p.recordHeart("w", 1, 4));
    EXPECT_FALSE(p.recordHeart("w", 1, 4));
    const LevelRecord r = p.levelProgress("w", 1);
    EXPECT_EQ(r.secrets.size(), 1u);
    EXPECT_EQ(r.brokenWalls.size(), 1u);
    EXPECT_EQ(r.hearts.size(), 1u);
}

TEST(ProgressState, HeartCountSumsAcrossAllLevels) {
    ProgressState p;
    p.recordHeart("a", 1, 1);
    p.recordHeart("a", 2, 1);
    p.recordHeart("b", 1, 9);
    p.recordHeart("b", 1, 9);  // duplicate
    EXPECT_EQ(p.heartCount(), 3);
}

TEST(ProgressState, LevelProgressForUntouchedLevelIsDefaultAndDoesNotCreateARecord) {
    const ProgressState p;
    const LevelRecord r = p.levelProgress("w", 9);
    EXPECT_FALSE(r.complete);
    EXPECT_TRUE(r.coins.empty());
    EXPECT_EQ(r.checkpoint, -1);
    EXPECT_TRUE(p.records().empty());
}

// ---- Currency --------------------------------------------------------------------------------

struct SpendCase { int balance, amount; bool ok; int after; };
void PrintTo(const SpendCase& c, std::ostream* os) { *os << "balance" << c.balance << "_spend" << c.amount; }
class SpendCoins : public ::testing::TestWithParam<SpendCase> {};

TEST_P(SpendCoins, EnforcesBalanceAndRejectsNegatives) {
    ProgressState p;
    p.restoreCoins(GetParam().balance);
    EXPECT_EQ(p.spendCoins(GetParam().amount), GetParam().ok);
    EXPECT_EQ(p.coins(), GetParam().after);
}

INSTANTIATE_TEST_SUITE_P(Boundaries, SpendCoins,
                         ::testing::Values(SpendCase{10, 10, true, 0},    // exactly the balance
                                           SpendCase{10, 11, false, 10},  // one too many
                                           SpendCase{10, 9, true, 1},
                                           SpendCase{10, 0, true, 10},    // free is allowed
                                           SpendCase{10, -1, false, 10},  // negative would mint coins
                                           SpendCase{0, 0, true, 0},
                                           SpendCase{0, 1, false, 0}));

// ---- Continue / last played --------------------------------------------------------------------

TEST(ProgressState, LastPlayedRoundTripsThroughItsKey) {
    ProgressState p;
    p.setLastPlayed("bamboo_forest", 7);
    const auto lp = p.lastPlayed();
    ASSERT_TRUE(lp.has_value());
    EXPECT_EQ(lp->first, "bamboo_forest");
    EXPECT_EQ(lp->second, 7);
}

class MalformedLastPlayed : public ::testing::TestWithParam<const char*> {};

TEST_P(MalformedLastPlayed, YieldsNoContinueTarget) {
    ProgressState p;
    p.restoreLastPlayedKey(GetParam());  // what a hand-edited or corrupt save could contain
    EXPECT_FALSE(p.lastPlayed().has_value());
}

INSTANTIATE_TEST_SUITE_P(Cases, MalformedLastPlayed,
                         ::testing::Values("", "noslash", "/05", "w/", "w/abc", "w/5x", "w/0", "w/-3",
                                           "w/99999999999999999999"),
                         [](const ::testing::TestParamInfo<const char*>& i) { return "key" + std::to_string(i.index); });

TEST(ProgressState, LastPlayedUsesTheLastSlashSoWorldIdsMayContainSlashes) {
    ProgressState p;
    p.restoreLastPlayedKey("a/b/04");
    const auto lp = p.lastPlayed();
    ASSERT_TRUE(lp.has_value());
    EXPECT_EQ(lp->first, "a/b");
    EXPECT_EQ(lp->second, 4);
}

// ---- hasProgress: each independent condition ---------------------------------------------------

TEST(ProgressState, HasProgressIsTrueForEachIndependentSignal) {
    { ProgressState p; p.markLevelComplete("w", 1);       EXPECT_TRUE(p.hasProgress()); }
    { ProgressState p; p.restoreCoins(1);                 EXPECT_TRUE(p.hasProgress()); }
    { ProgressState p; p.setLastPlayed("w", 1);           EXPECT_TRUE(p.hasProgress()); }
    { ProgressState p; p.abilities().unlock("sword");     EXPECT_TRUE(p.hasProgress()); }
    { ProgressState p; p.abilities().unlock("doubleJump"); EXPECT_TRUE(p.hasProgress()); }
    { ProgressState p; p.abilities().unlock("boomerang"); EXPECT_TRUE(p.hasProgress()); }
}

// ---- Relics, cosmetics, upgrades ---------------------------------------------------------------

TEST(ProgressState, RelicsAreSetLike) {
    ProgressState p;
    EXPECT_FALSE(p.ownsRelic("master_seal"));
    EXPECT_TRUE(p.addRelic("master_seal"));
    EXPECT_FALSE(p.addRelic("master_seal"));
    EXPECT_TRUE(p.ownsRelic("master_seal"));
}

TEST(ProgressState, UpgradeLevelDefaultsToZero) {
    ProgressState p;
    EXPECT_EQ(p.upgradeLevel("nope"), 0);
    p.setUpgradeLevel("sharp_edge", 2);
    EXPECT_EQ(p.upgradeLevel("sharp_edge"), 2);
}

// ---- Loadout assembly (integration with ItemDatabase) ------------------------------------------

class LoadoutTest : public ::testing::Test {
  protected:
    ItemDatabase items = ItemDatabase::load(test::assetPath("data/items.json"));
};

TEST_F(LoadoutTest, BaseHealthPlusOnePerHeartContainer) {
    ProgressState p;
    EXPECT_EQ(p.loadout(5, items).maxHealth, 5);
    p.recordHeart("a", 1, 1);
    p.recordHeart("a", 2, 1);
    EXPECT_EQ(p.loadout(5, items).maxHealth, 7);
}

TEST_F(LoadoutTest, CarriesAbilitiesAndRelics) {
    ProgressState p;
    p.abilities().unlock("sword");
    p.addRelic("master_seal");
    const Loadout l = p.loadout(5, items);
    EXPECT_TRUE(l.abilities.sword);
    EXPECT_FALSE(l.abilities.boomerang);
    EXPECT_TRUE(l.relics.count("master_seal"));
}

TEST_F(LoadoutTest, EveryShippedUpgradeScalesLinearlyWithItsLevel) {
    ASSERT_FALSE(items.upgrades().empty());
    for (const UpgradeDef& u : items.upgrades()) {
        ProgressState p;
        p.setUpgradeLevel(u.id, 3);
        const Loadout l = p.loadout(5, items);
        const int bonus = 3 * u.perLevel;
        if (u.effect == UpgradeDef::Effect::SwordDamage) {
            EXPECT_EQ(l.swordDamageBonus, bonus) << u.id;
            EXPECT_EQ(l.boomerangDamageBonus, 0) << u.id;
        } else {
            EXPECT_EQ(l.boomerangDamageBonus, bonus) << u.id;
            EXPECT_EQ(l.swordDamageBonus, 0) << u.id;
        }
    }
}

TEST_F(LoadoutTest, UnknownUpgradeIdsInTheSaveAreIgnored) {
    ProgressState p;
    p.setUpgradeLevel("removed_in_a_later_version", 9);
    const Loadout l = p.loadout(5, items);
    EXPECT_EQ(l.swordDamageBonus, 0);
    EXPECT_EQ(l.boomerangDamageBonus, 0);
}

// ---- Map pieces --------------------------------------------------------------------------

TEST(ProgressState, MapPiecesAreSetLikeAndCountAsProgress) {
    ProgressState p;
    EXPECT_FALSE(p.ownsMapPiece("map_a"));
    EXPECT_TRUE(p.addMapPiece("map_a"));
    EXPECT_FALSE(p.addMapPiece("map_a"));  // second pickup is not new
    EXPECT_TRUE(p.ownsMapPiece("map_a"));
    EXPECT_TRUE(p.hasProgress());
}

class MapPieceUnlock : public ::testing::Test {
  protected:
    void SetUp() override {
        file = dir.write("worlds.json", R"({"worlds":[
          {"id":"a","name":"A","levelCount":2,"levelPattern":"a/{NN}.tmj","mapPiece":"map_a"},
          {"id":"b","name":"B","levelCount":2,"levelPattern":"b/{NN}.tmj","mapPiece":"map_b"},
          {"id":"c","name":"C","levelCount":2,"levelPattern":"c/{NN}.tmj"}]})");
        db = WorldDatabase::load(file);
    }
    test::TempDir dir;
    std::filesystem::path file;
    WorldDatabase db;
    ProgressState p;
};

TEST_F(MapPieceUnlock, NextWorldNeedsItsPieceNotJustTheBossLevel) {
    p.markLevelComplete("a", 1);
    p.markLevelComplete("a", 2);
    EXPECT_FALSE(p.worldUnlocked(db, 1)) << "boss level done but the piece was not collected";
    p.addMapPiece("map_b");
    EXPECT_TRUE(p.worldUnlocked(db, 1));
}

TEST_F(MapPieceUnlock, AnIslandsOwnPieceUnlocksIt) {
    p.addMapPiece("map_a");
    EXPECT_FALSE(p.worldUnlocked(db, 1));
    p.addMapPiece("map_b");
    EXPECT_TRUE(p.worldUnlocked(db, 1));
    EXPECT_FALSE(p.worldUnlocked(db, 2)) << "world c defines no piece: it needs b's last level";
}

TEST_F(MapPieceUnlock, WorldsWithoutAPieceKeepTheLastLevelRule) {
    p.markLevelComplete("b", 2);
    EXPECT_TRUE(p.worldUnlocked(db, 2));
}

TEST_F(MapPieceUnlock, ABossDropsTheNextIslandsPiece) {
    EXPECT_EQ(ProgressState::bossMapPiece(db, 0), "map_b");
    EXPECT_EQ(ProgressState::bossMapPiece(db, 2), "") << "nothing after the last island";
}

TEST(ProgressState, ResetWorldRecordsKeepsOnlyHeartsAndOnlyForThatWorld) {
    ProgressState p;
    p.markLevelComplete("a", 1);
    p.recordHeart("a", 2, 9);
    p.recordCoin("a", 2, 4, 1);
    p.markLevelComplete("b", 1);
    p.setLastPlayed("a", 2);
    p.resetWorldRecordsKeepingHearts("a");
    EXPECT_FALSE(p.levelComplete("a", 1));
    EXPECT_TRUE(p.levelProgress("a", 2).coins.empty());
    EXPECT_EQ(p.heartCount(), 1);
    EXPECT_TRUE(p.levelComplete("b", 1));
    EXPECT_TRUE(p.lastPlayedKey().empty());
    EXPECT_EQ(p.coins(), 1) << "the coin balance is not a level record";
}

TEST(ProgressState, ResetWorldRecordsDoesNotTouchWorldsSharingAPrefix) {
    ProgressState p;
    p.markLevelComplete("bamboo", 1);
    p.markLevelComplete("bamboo_forest", 1);
    p.resetWorldRecordsKeepingHearts("bamboo");
    EXPECT_TRUE(p.levelComplete("bamboo_forest", 1));
}
