#include "world/WorldDatabase.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

using namespace pp;

TEST(WorldDatabase, ReadsTheMapPieceAndDefaultsItToEmpty) {
    test::TempDir dir;
    const auto file = dir.write("worlds.json", R"({"worlds":[
      {"id":"a","name":"A","levelCount":5,"levelPattern":"a/{NN}.tmj","mapPiece":"map_a"},
      {"id":"b","name":"B","levelPattern":"b/{NN}.tmj"}]})");
    const auto db = WorldDatabase::load(file);
    ASSERT_EQ(db.worlds().size(), 2u);
    EXPECT_EQ(db.worlds()[0].mapPiece, "map_a");
    EXPECT_TRUE(db.worlds()[1].mapPiece.empty());
    EXPECT_EQ(db.worlds()[1].levelCount, kLevelsPerWorld) << "default is the design's five levels";
}

TEST(WorldDatabase, LevelPathPadsTheLevelNumber) {
    WorldDef w;
    w.levelPattern = "levels/x/level_{NN}.tmj";
    EXPECT_EQ(w.levelPath(5), "levels/x/level_05.tmj");
}

TEST(WorldDatabase, RejectsAPatternWithoutTheLevelToken) {
    test::TempDir dir;
    const auto file = dir.write("w.json", R"({"worlds":[{"id":"a","levelPattern":"a.tmj"}]})");
    EXPECT_THROW((void)WorldDatabase::load(file), std::runtime_error);
}
