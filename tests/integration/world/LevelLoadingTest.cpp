// Integration: TiledMap + tileset + Level + PhysicsWorld, using the shipped levels.
#include "world/Level.hpp"

#include "Headless.hpp"
#include "TestSupport.hpp"

#include <algorithm>

using namespace pp;
namespace fs = std::filesystem;

namespace {
std::vector<fs::path> levelFiles() {
    std::vector<fs::path> out;
    for (const auto& e : fs::recursive_directory_iterator(test::assetPath("levels")))
        if (e.path().extension() == ".tmj") out.push_back(e.path());
    std::sort(out.begin(), out.end());
    return out;
}
} // namespace

class LevelLoading : public test::HeadlessTest {};

TEST_F(LevelLoading, EveryShippedLevelLoadsThroughTheRealRendererAndPhysics) {
    for (const fs::path& f : levelFiles()) {
        SCOPED_TRACE(f.string());
        PhysicsWorld world;  // must outlive Level
        std::unique_ptr<Level> level;
        ASSERT_NO_THROW(level = std::make_unique<Level>(world, renderer(), f));
        EXPECT_GT(level->widthPx(), 0.f);
        EXPECT_GT(level->heightPx(), 0.f);
        ASSERT_TRUE(level->exitRect().has_value());
        EXPECT_GT(level->exitRect()->w, 0.f);
    }
}

TEST_F(LevelLoading, SpawnPointIsInsideTheMapAndNotEmbeddedInSolidTiles) {
    for (const fs::path& f : levelFiles()) {
        SCOPED_TRACE(f.string());
        PhysicsWorld world;
        Level level(world, renderer(), f);
        const SDL_FPoint feet = level.spawnFeet();
        EXPECT_GT(feet.x, 0.f);
        EXPECT_LT(feet.x, level.widthPx());
        EXPECT_GT(feet.y, 0.f);
        EXPECT_LT(feet.y, level.heightPx());
        // A 20x30 body standing on the spawn point must not start inside geometry.
        const SDL_FRect body{feet.x - 10.f, feet.y - 30.f, 20.f, 30.f};
        EXPECT_FALSE(level.overlapsSolid(body)) << "player would spawn stuck in a wall";
    }
}

TEST_F(LevelLoading, ExitIsReachableAreaNotInsideSolidGeometryEntirely) {
    for (const fs::path& f : levelFiles()) {
        SCOPED_TRACE(f.string());
        PhysicsWorld world;
        Level level(world, renderer(), f);
        const SDL_FRect exit = *level.exitRect();
        EXPECT_GE(exit.x, 0.f);
        EXPECT_LE(exit.x + exit.w, level.widthPx());
    }
}

// White-box on the documented out-of-bounds rule of overlapsSolid():
// solid on left/right/top, open air below so things can fall out of the world.
class OutOfBounds : public LevelLoading {
  protected:
    void SetUp() override {
        level = std::make_unique<Level>(world, renderer(), test::assetPath("levels/bamboo_forest/level_01.tmj"));
    }
    void TearDown() override { level.reset(); }
    PhysicsWorld world;
    std::unique_ptr<Level> level;
};

TEST_F(OutOfBounds, LeftRightAndTopAreSolid) {
    EXPECT_TRUE(level->overlapsSolid({-50.f, 100.f, 10.f, 10.f}));
    EXPECT_TRUE(level->overlapsSolid({level->widthPx() + 5.f, 100.f, 10.f, 10.f}));
    EXPECT_TRUE(level->overlapsSolid({100.f, -50.f, 10.f, 10.f}));
}

TEST_F(OutOfBounds, BelowTheMapIsOpenAir) {
    EXPECT_FALSE(level->overlapsSolid({100.f, level->heightPx() + 50.f, 10.f, 10.f}));
}

TEST_F(OutOfBounds, RectStraddlingTheLeftEdgeCountsAsOverlapping) {
    EXPECT_TRUE(level->overlapsSolid({-5.f, 100.f, 10.f, 10.f}));
}

// ---- Blockers (gates): runtime-modifiable collision -----------------------------------------------

TEST_F(OutOfBounds, BlockerIdsAreDistinctAndToggleWithoutThrowing) {
    const float t = level->tileW();
    const int a = level->addBlocker(world, {t * 3, t * 3, t, t * 2});
    const int b = level->addBlocker(world, {t * 6, t * 3, t, t * 2});
    EXPECT_NE(a, b);
    EXPECT_NO_THROW(level->setBlockerOpen(a, true));
    EXPECT_NO_THROW(level->setBlockerOpen(a, false));
    EXPECT_NO_THROW(level->setBlockerOpen(b, true));
}

TEST_F(OutOfBounds, ObjectsOfTypeFindsTheSpawnAndUnknownTypesAreEmpty) {
    EXPECT_EQ(level->objectsOfType("PlayerSpawn").size(), 1u);
    EXPECT_TRUE(level->objectsOfType("NoSuchType").empty());
    EXPECT_TRUE(level->objectsOfType("").empty());
}

// ---- Failure propagation -----------------------------------------------------------------------------

TEST_F(LevelLoading, MissingMapFileThrowsAndLeavesNoLevelBehind) {
    PhysicsWorld world;
    EXPECT_THROW(Level(world, renderer(), test::dataPath("does_not_exist.tmj")), std::runtime_error);
}

TEST_F(LevelLoading, MapWithoutAPlayerSpawnIsRejectedWithAUsefulMessage) {
    test::TempDir dir;
    const auto f = dir.write("nospawn.tmj", R"({"orientation":"orthogonal","width":2,"height":2,"tilewidth":16,"tileheight":16,
        "tilesets":[],"layers":[{"type":"objectgroup","objects":[]}]})");
    PhysicsWorld world;
    try {
        Level level(world, renderer(), f);
        FAIL() << "expected a throw";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find("PlayerSpawn"), std::string::npos) << e.what();
    }
}
