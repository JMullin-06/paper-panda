#include "save/SaveFile.hpp"

#include "TestSupport.hpp"

#include <fstream>
#include <SDL3/SDL.h>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using namespace pp;
using LoadStatus = SaveFile::LoadStatus;
namespace fs = std::filesystem;

namespace {

SaveData richData() {
    SaveData d;
    d.progress.abilities().unlock("sword");
    d.progress.abilities().unlock("boomerang");
    d.progress.markLevelComplete("bamboo_forest", 1);
    d.progress.recordCoin("bamboo_forest", 2, 5, 3);
    d.progress.recordCoin("bamboo_forest", 2, 6, 2);
    d.progress.recordSecret("bamboo_forest", 3, 9);
    d.progress.recordBrokenWall("bamboo_forest", 3, 12);
    d.progress.recordHeart("bamboo_forest", 2, 21);
    d.progress.markBossDefeated("bamboo_forest", 12);
    d.progress.setCheckpoint("bamboo_forest", 4, 30);
    d.progress.setLastPlayed("bamboo_forest", 4);
    d.progress.addRelic("master_seal");
    d.progress.addMapPiece("map_bamboo_forest");
    d.progress.setUpgradeLevel("sharp_edge", 2);
    d.progress.addCosmetic("red_scarf");
    d.progress.equipCosmetic("red_scarf");
    d.settings.masterVolume = 0.25f;
    d.settings.fullscreen = true;
    d.settings.windowWidth = 1920;
    d.settings.windowHeight = 1080;
    d.settings.vsync = false;
    d.bindings[0] = {Binding::key(SDL_SCANCODE_Q), Binding::key(SDL_SCANCODE_K)};
    return d;
}

} // namespace

class SaveFileTest : public ::testing::Test {
  protected:
    test::TempDir dir;
    SaveFile file{dir / "save.json"};
};

TEST_F(SaveFileTest, MissingFileMeansFreshInstall) {
    const auto r = file.load();
    EXPECT_EQ(r.status, LoadStatus::Missing);
    EXPECT_TRUE(r.message.empty());
    EXPECT_FALSE(r.data.progress.hasProgress());
}

TEST_F(SaveFileTest, RoundTripPreservesEverything) {
    const SaveData in = richData();
    file.save(in);
    const auto r = file.load();
    ASSERT_EQ(r.status, LoadStatus::Loaded);
    const SaveData& out = r.data;

    EXPECT_TRUE(out.progress.abilities().sword);
    EXPECT_FALSE(out.progress.abilities().doubleJump);
    EXPECT_TRUE(out.progress.abilities().boomerang);
    EXPECT_EQ(out.progress.coins(), 5);
    EXPECT_TRUE(out.progress.levelComplete("bamboo_forest", 1));
    const LevelRecord l2 = out.progress.levelProgress("bamboo_forest", 2);
    EXPECT_EQ(l2.coins, (std::set<int>{5, 6}));
    EXPECT_EQ(l2.hearts, (std::set<int>{21}));
    EXPECT_EQ(out.progress.levelProgress("bamboo_forest", 3).secrets, (std::set<int>{9}));
    EXPECT_EQ(out.progress.levelProgress("bamboo_forest", 3).brokenWalls, (std::set<int>{12}));
    EXPECT_TRUE(out.progress.levelProgress("bamboo_forest", 12).bossDefeated);
    EXPECT_EQ(out.progress.levelProgress("bamboo_forest", 4).checkpoint, 30);
    EXPECT_EQ(out.progress.lastPlayedKey(), "bamboo_forest/04");
    EXPECT_TRUE(out.progress.ownsRelic("master_seal"));
    EXPECT_TRUE(out.progress.ownsMapPiece("map_bamboo_forest"));
    EXPECT_FALSE(out.progress.ownsMapPiece("map_sunken_temple"));
    EXPECT_EQ(out.progress.upgradeLevel("sharp_edge"), 2);
    EXPECT_TRUE(out.progress.ownsCosmetic("red_scarf"));
    EXPECT_EQ(out.progress.equippedCosmetic(), "red_scarf");
    EXPECT_FLOAT_EQ(out.settings.masterVolume, 0.25f);
    EXPECT_TRUE(out.settings.fullscreen);
    EXPECT_EQ(out.settings.windowWidth, 1920);
    EXPECT_FALSE(out.settings.vsync);
    EXPECT_EQ(out.bindings[0], in.bindings[0]);
    EXPECT_TRUE(out.bindings[1].empty());  // untouched action keeps its default
}

TEST_F(SaveFileTest, SavingTwiceKeepsThePreviousSaveAsBackup) {
    SaveData a;
    a.progress.restoreCoins(1);
    file.save(a);
    SaveData b;
    b.progress.restoreCoins(2);
    file.save(b);
    EXPECT_TRUE(fs::exists(dir / "save.json.bak"));
    EXPECT_FALSE(fs::exists(dir / "save.json.tmp"));  // temp file never left behind
    EXPECT_EQ(file.load().data.progress.coins(), 2);
    EXPECT_EQ(SaveFile(dir / "save.json.bak").load().data.progress.coins(), 1);
}

TEST_F(SaveFileTest, SaveCreatesMissingParentDirectories) {
    SaveFile nested(dir / "a" / "b" / "save.json");
    EXPECT_NO_THROW(nested.save(SaveData{}));
    EXPECT_TRUE(fs::exists(dir / "a" / "b" / "save.json"));
}

TEST_F(SaveFileTest, SaveWithEmptyPathThrows) {
    EXPECT_THROW(SaveFile{}.save(SaveData{}), std::runtime_error);
}

TEST_F(SaveFileTest, SaveFailsLoudlyWhenThePathIsADirectory) {
    fs::create_directories(dir / "save.json");  // a directory squats on the save path
    EXPECT_THROW(file.save(SaveData{}), std::runtime_error);
}

// ---- Corruption handling: the player's progress must never be silently destroyed ------------

TEST_F(SaveFileTest, CorruptMainWithGoodBackupRecoversAndKeepsTheDamagedFile) {
    SaveData good;
    good.progress.restoreCoins(7);
    file.save(good);
    file.save(good);  // second save produces the .bak
    dir.write("save.json", "{ this is not json");

    const auto r = file.load();
    EXPECT_EQ(r.status, LoadStatus::Recovered);
    EXPECT_EQ(r.data.progress.coins(), 7);
    EXPECT_FALSE(r.message.empty());
    EXPECT_TRUE(fs::exists(dir / "save.json.corrupt"));  // kept for inspection, not deleted
}

TEST_F(SaveFileTest, OnlyBackupPresentIsRestored) {
    SaveData good;
    good.progress.restoreCoins(4);
    file.save(good);
    file.save(good);
    fs::remove(dir / "save.json");
    const auto r = file.load();
    EXPECT_EQ(r.status, LoadStatus::Recovered);
    EXPECT_EQ(r.data.progress.coins(), 4);
}

TEST_F(SaveFileTest, CorruptMainAndNoBackupIsUnreadableButKeptOnDisk) {
    dir.write("save.json", "garbage");
    const auto r = file.load();
    EXPECT_EQ(r.status, LoadStatus::Unreadable);
    EXPECT_FALSE(r.message.empty());
    EXPECT_FALSE(r.data.progress.hasProgress());
    EXPECT_TRUE(fs::exists(dir / "save.json.unreadable"));
    EXPECT_FALSE(fs::exists(dir / "save.json"));  // a fresh save can now be written safely
}

TEST_F(SaveFileTest, CorruptMainAndCorruptBackupIsUnreadable) {
    dir.write("save.json", "garbage");
    dir.write("save.json.bak", "also garbage");
    EXPECT_EQ(file.load().status, LoadStatus::Unreadable);
}

class BadSaveDocuments : public SaveFileTest, public ::testing::WithParamInterface<const char*> {};

TEST_P(BadSaveDocuments, AreRejectedAsUnreadableWithoutThrowing) {
    dir.write("save.json", GetParam());
    SaveFile::LoadResult r;
    ASSERT_NO_THROW(r = file.load());  // load() is documented as never throwing
    EXPECT_EQ(r.status, LoadStatus::Unreadable);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, BadSaveDocuments,
    ::testing::Values("", "null", "[]", "42", "\"str\"", "{}",                    // wrong shape / no version
                      R"({"version":0})", R"({"version":3})", R"({"version":-1})", // version outside [1,kVersion]
                      R"({"version":"1"})",                                        // wrong type for version
                      R"({"version":1,"progress":{"levels":{"w/01":{"coins":["x"]}}}})",
                      R"({"version":1,"progress":{"relics":[1,2]}})",
                      R"({"version":2,"progress":{"mapPieces":[1]}})",
                      R"({"version":1,"progress":{"upgrades":{"a":"high"}}})"),
    [](const ::testing::TestParamInfo<const char*>& i) { return "doc" + std::to_string(i.index); });

TEST_F(SaveFileTest, MinimalValidDocumentLoadsWithDefaults) {
    dir.write("save.json", R"({"version":1})");
    const auto r = file.load();
    EXPECT_EQ(r.status, LoadStatus::Loaded);
    EXPECT_FALSE(r.data.progress.hasProgress());
}

// ---- Tolerance of hand-edited saves ---------------------------------------------------------------

TEST_F(SaveFileTest, OutOfRangeValuesAreClampedOnLoad) {
    dir.write("save.json", R"({"version":1,
        "progress":{"coins":-50,"upgrades":{"sharp_edge":-4}},
        "settings":{"masterVolume":9,"sfxVolume":-1,"windowWidth":1,"windowHeight":99999}})");
    const auto r = file.load();
    ASSERT_EQ(r.status, LoadStatus::Loaded);
    EXPECT_EQ(r.data.progress.coins(), 0);
    EXPECT_EQ(r.data.progress.upgradeLevel("sharp_edge"), 0);
    EXPECT_FLOAT_EQ(r.data.settings.masterVolume, 1.f);
    EXPECT_FLOAT_EQ(r.data.settings.sfxVolume, 0.f);
    EXPECT_EQ(r.data.settings.windowWidth, 640);
    EXPECT_EQ(r.data.settings.windowHeight, 4320);
}

TEST_F(SaveFileTest, UnknownKeysAndMouseButtonsInBindingsAreDropped) {
    dir.write("save.json", R"({"version":1,"bindings":{
        "jump":[{"key":"Space"},{"key":"NotARealKey"},{"mouse":9},{"mouse":2},{"neither":1}],
        "no_such_action":[{"key":"A"}]}})");
    const auto r = file.load();
    ASSERT_EQ(r.status, LoadStatus::Loaded);
    // Find the jump action by its id rather than assuming an enum order.
    std::size_t jump = kActionCount;
    for (std::size_t i = 0; i < kActionCount; ++i)
        if (std::string(kActionIds[i]) == "jump") jump = i;
    ASSERT_LT(jump, kActionCount) << "action id 'jump' no longer exists; update this test";
    EXPECT_EQ(r.data.bindings[jump],
              (std::vector<Binding>{Binding::key(SDL_SCANCODE_SPACE)}));
}

TEST_F(SaveFileTest, LegacyMouseAttackBindingsLoadEmptyAndAreNotWrittenBack) {
    dir.write("save.json", R"({"version":2,"bindings":{
        "swordAttack":[{"mouse":1}], "boomerangThrow":[{"mouse":3}]}})");
    const auto r = file.load();
    ASSERT_EQ(r.status, LoadStatus::Loaded);
    for (const auto& list : r.data.bindings) EXPECT_TRUE(list.empty());

    file.save(r.data);
    std::ifstream in(dir / "save.json");
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    EXPECT_EQ(text.find("\"mouse\""), std::string::npos) << text;
}

TEST_F(SaveFileTest, UnknownTopLevelFieldsAreIgnoredForForwardCompatibility) {
    dir.write("save.json", R"({"version":1,"future_feature":{"x":1}})");
    EXPECT_EQ(file.load().status, LoadStatus::Loaded);
}

TEST_F(SaveFileTest, UnicodeAndOddRelicIdsSurviveRoundTrip) {
    SaveData d;
    d.progress.addRelic("pandä \"quoted\" \\ id");
    file.save(d);
    EXPECT_TRUE(file.load().data.progress.ownsRelic("pandä \"quoted\" \\ id"));
}

// ---- archive() ---------------------------------------------------------------------------------

TEST_F(SaveFileTest, ArchiveCopiesTheCurrentSaveUnderATag) {
    SaveData d;
    d.progress.restoreCoins(9);
    file.save(d);
    file.archive("before_reset");
    ASSERT_TRUE(fs::exists(dir / "save.before_reset.json"));
    EXPECT_EQ(SaveFile(dir / "save.before_reset.json").load().data.progress.coins(), 9);
}

TEST_F(SaveFileTest, ArchiveWithNothingToArchiveIsANoOp) {
    EXPECT_NO_THROW(file.archive("x"));
    EXPECT_FALSE(fs::exists(dir / "save.x.json"));
}

TEST(SaveFilePaths, DefaultPathEndsInSaveJson) {
    EXPECT_EQ(SaveFile::defaultPath().filename(), "save.json");
}

// ---- Migration 1 -> 2 (Bamboo Forest redesigned as five levels) --------------------------

TEST_F(SaveFileTest, Version1SaveDropsBambooLevelRecordsButKeepsPermanentProgress) {
    dir.write("save.json", R"({"version":1,"progress":{
      "coins":42,"lastPlayed":"bamboo_forest/12",
      "abilities":{"sword":true,"doubleJump":true},
      "relics":["master_seal"],
      "levels":{
        "bamboo_forest/01":{"complete":true,"coins":[1,2],"hearts":[]},
        "bamboo_forest/02":{"complete":true,"hearts":[21],"coins":[3],"checkpoint":7},
        "bamboo_forest/12":{"complete":true,"bossDefeated":true},
        "sunken_temple/01":{"complete":true}}}})");
    const auto r = file.load();
    ASSERT_EQ(r.status, LoadStatus::Loaded);
    const ProgressState& p = r.data.progress;
    EXPECT_EQ(p.coins(), 42);
    EXPECT_TRUE(p.abilities().sword);
    EXPECT_TRUE(p.abilities().doubleJump);
    EXPECT_TRUE(p.ownsRelic("master_seal"));
    EXPECT_FALSE(p.levelComplete("bamboo_forest", 1));
    EXPECT_FALSE(p.levelProgress("bamboo_forest", 12).bossDefeated);
    EXPECT_EQ(p.levelProgress("bamboo_forest", 2).checkpoint, -1);
    EXPECT_TRUE(p.levelProgress("bamboo_forest", 2).coins.empty());
    EXPECT_EQ(p.levelProgress("bamboo_forest", 2).hearts, (std::set<int>{21}))
        << "heart containers are permanent upgrades";
    EXPECT_EQ(p.heartCount(), 1);
    EXPECT_TRUE(p.levelComplete("sunken_temple", 1)) << "other worlds are untouched";
    EXPECT_FALSE(p.lastPlayed().has_value()) << "Continue must not point at a level that moved";
}

TEST_F(SaveFileTest, Version2SaveIsNotMigratedAgain) {
    SaveData d;
    d.progress.markLevelComplete("bamboo_forest", 1);
    file.save(d);
    EXPECT_TRUE(file.load().data.progress.levelComplete("bamboo_forest", 1));
}
