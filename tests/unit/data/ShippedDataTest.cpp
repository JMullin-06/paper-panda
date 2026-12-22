// Data-validation tests over the REAL shipped assets. These catch a bad edit to a JSON
// file or a Tiled map before the game does, and verify cross-file references.
#include "gameplay/BoomerangConfig.hpp"
#include "gameplay/BossDef.hpp"
#include "gameplay/EnemyDef.hpp"
#include "gameplay/SwordConfig.hpp"
#include "progress/Items.hpp"
#include "render/AnimationSet.hpp"
#include "render/Theme.hpp"
#include "world/TiledMap.hpp"
#include "world/WorldDatabase.hpp"
#include "gameplay/Abilities.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>

using namespace pp;
using pp::test::assetPath;
namespace fs = std::filesystem;

TEST(ShippedData, EveryDataFileLoads) {
    EXPECT_NO_THROW((void)WorldDatabase::load(assetPath("data/worlds.json")));
    EXPECT_NO_THROW((void)EnemyDatabase::load(assetPath("data/enemies.json")));
    EXPECT_NO_THROW((void)BossDatabase::load(assetPath("data/bosses.json")));
    EXPECT_NO_THROW((void)ItemDatabase::load(assetPath("data/items.json")));
    EXPECT_NO_THROW((void)ThemeDatabase::load(assetPath("data/themes.json")));
    EXPECT_NO_THROW((void)SwordConfig::load(assetPath("data/weapons.json")));
    EXPECT_NO_THROW((void)BoomerangConfig::load(assetPath("data/weapons.json")));
    EXPECT_NO_THROW((void)AnimationSet::load(assetPath("data/panda_animations.json")));
}

TEST(ShippedData, WorldIdsAreUniqueAndLevelPathsAreWellFormed) {
    const auto db = WorldDatabase::load(assetPath("data/worlds.json"));
    std::set<std::string> ids;
    for (const WorldDef& w : db.worlds()) {
        EXPECT_TRUE(ids.insert(w.id).second) << "duplicate world id " << w.id;
        EXPECT_EQ(w.levelPath(1).find("{NN}"), std::string::npos) << w.id;
        EXPECT_NE(w.levelPath(1), w.levelPath(2)) << w.id;
        EXPECT_NE(w.levelPath(1).find("01"), std::string::npos) << w.levelPath(1);
    }
}

namespace {
std::vector<fs::path> allLevelFiles() {
    std::vector<fs::path> out;
    for (const auto& e : fs::recursive_directory_iterator(assetPath("levels")))
        if (e.path().extension() == ".tmj") out.push_back(e.path());
    std::sort(out.begin(), out.end());
    return out;
}
} // namespace

TEST(ShippedData, AtLeastOneLevelShips) { EXPECT_FALSE(allLevelFiles().empty()); }

TEST(ShippedData, EveryLevelFileParsesAsATiledMap) {
    for (const fs::path& f : allLevelFiles()) {
        SCOPED_TRACE(f.string());
        TiledMap m;
        ASSERT_NO_THROW(m = TiledMap::load(f));
        EXPECT_GT(m.width, 0);
        EXPECT_GT(m.height, 0);
        EXPECT_GT(m.tileWidth, 0);
        EXPECT_FALSE(m.tilesets.empty());
        for (const auto& layer : m.tileLayers)
            EXPECT_EQ(layer.gids.size(), static_cast<std::size_t>(layer.width) * layer.height) << layer.name;
    }
}

TEST(ShippedData, EveryLevelHasExactlyOneSpawnAndOneExit) {
    for (const fs::path& f : allLevelFiles()) {
        SCOPED_TRACE(f.string());
        const TiledMap m = TiledMap::load(f);
        const auto count = [&](const char* type) {
            return std::count_if(m.objects.begin(), m.objects.end(),
                                 [&](const TiledObject& o) { return o.type == type; });
        };
        EXPECT_EQ(count("PlayerSpawn"), 1);
        EXPECT_EQ(count("LevelExit"), 1);
    }
}

TEST(ShippedData, ObjectIdsAreUniqueWithinEachLevel_SavesDependOnThem) {
    for (const fs::path& f : allLevelFiles()) {
        SCOPED_TRACE(f.string());
        const TiledMap m = TiledMap::load(f);
        std::set<int> ids;
        for (const TiledObject& o : m.objects) EXPECT_TRUE(ids.insert(o.id).second) << "duplicate id " << o.id;
    }
}

TEST(ShippedData, ObjectsStayInsideTheirMap) {
    for (const fs::path& f : allLevelFiles()) {
        SCOPED_TRACE(f.string());
        const TiledMap m = TiledMap::load(f);
        const float w = static_cast<float>(m.width * m.tileWidth);
        const float h = static_cast<float>(m.height * m.tileHeight);
        for (const TiledObject& o : m.objects) {
            EXPECT_GE(o.bounds.x, 0.f) << o.type << " #" << o.id;
            EXPECT_GE(o.bounds.y, 0.f) << o.type << " #" << o.id;
            EXPECT_LE(o.bounds.x, w) << o.type << " #" << o.id;
            EXPECT_LE(o.bounds.y, h) << o.type << " #" << o.id;
        }
    }
}

// ---- Cross-references from level objects into the data files ------------------------------------

TEST(ShippedData, EveryEnemyObjectReferencesAKnownEnemyDefinition) {
    const auto enemies = EnemyDatabase::load(assetPath("data/enemies.json"));
    for (const fs::path& f : allLevelFiles()) {
        const TiledMap m = TiledMap::load(f);
        for (const TiledObject& o : m.objects) {
            if (o.type != "Enemy") continue;
            const std::string id = o.properties.getString("enemy");
            EXPECT_NE(enemies.find(id), nullptr) << f.filename() << ": enemy '" << id << "' (object #" << o.id << ")";
        }
    }
}

TEST(ShippedData, EveryBossObjectReferencesAKnownBossDefinition) {
    const auto bosses = BossDatabase::load(assetPath("data/bosses.json"));
    for (const fs::path& f : allLevelFiles()) {
        const TiledMap m = TiledMap::load(f);
        for (const TiledObject& o : m.objects) {
            if (o.type != "Boss") continue;
            const std::string id = o.properties.getString("boss");
            EXPECT_NE(bosses.find(id), nullptr) << f.filename() << ": boss '" << id << "'";
        }
    }
}

TEST(ShippedData, EveryAbilityPickupNamesAKnownAbility) {
    for (const fs::path& f : allLevelFiles()) {
        const TiledMap m = TiledMap::load(f);
        for (const TiledObject& o : m.objects) {
            if (o.type != "AbilityPickup") continue;
            const std::string id = o.properties.getString("ability");
            EXPECT_TRUE(Abilities::isKnown(id)) << f.filename() << ": ability '" << id << "'";
        }
    }
}

TEST(ShippedData, EveryRelicObjectReferencesAKnownRelic) {
    const auto items = ItemDatabase::load(assetPath("data/items.json"));
    for (const fs::path& f : allLevelFiles()) {
        const TiledMap m = TiledMap::load(f);
        for (const TiledObject& o : m.objects) {
            if (o.type != "Relic") continue;
            const std::string id = o.properties.getString("id");
            EXPECT_NE(items.relic(id), nullptr) << f.filename() << ": relic '" << id << "'";
        }
    }
}

TEST(ShippedData, EveryShopItemHasAPositivePrice) {
    const auto items = ItemDatabase::load(assetPath("data/items.json"));
    for (const auto& u : items.upgrades()) {
        EXPECT_FALSE(u.prices.empty()) << u.id;
        for (int p : u.prices) EXPECT_GT(p, 0) << u.id;
        EXPECT_GT(u.perLevel, 0) << u.id;
    }
    for (const auto& c : items.cosmetics()) EXPECT_GE(c.price, 0) << c.id;
}

TEST(ShippedData, EveryWorldThatHasLevelsOnDiskHasATheme) {
    const auto worlds = WorldDatabase::load(assetPath("data/worlds.json"));
    const auto themes = ThemeDatabase::load(assetPath("data/themes.json"));
    for (const WorldDef& w : worlds.worlds()) {
        const bool built = fs::exists(fs::path(PP_ASSET_DIR).parent_path() / w.levelPath(1));
        if (!built) continue;  // planned-but-unbuilt worlds are reported by PlannedContent below
        for (int n = 1; n <= w.levelCount; ++n)
            EXPECT_NE(themes.find(themes.themeFor(w.id, n)), nullptr) << w.id << "/" << n;
    }
}

TEST(ShippedData, EveryWorldHasFiveLevelsAndANamedMapPiece) {
    const auto worlds = WorldDatabase::load(assetPath("data/worlds.json"));
    const auto items = ItemDatabase::load(assetPath("data/items.json"));
    for (const WorldDef& w : worlds.worlds()) {
        EXPECT_EQ(w.levelCount, kLevelsPerWorld) << w.id;
        ASSERT_FALSE(w.mapPiece.empty()) << w.id;
        EXPECT_NE(items.mapPiece(w.mapPiece), nullptr) << w.id << ": piece '" << w.mapPiece << "'";
    }
}

// Informational: lists planned content that has no level file yet. Never fails; the output
// shows up in `ctest -V` so the gap stays visible without blocking development.
TEST(ShippedData, PlannedContentReport) {
    const auto worlds = WorldDatabase::load(assetPath("data/worlds.json"));
    int missing = 0, total = 0;
    for (const WorldDef& w : worlds.worlds())
        for (int n = 1; n <= w.levelCount; ++n) {
            ++total;
            if (!fs::exists(fs::path(PP_ASSET_DIR).parent_path() / w.levelPath(n))) ++missing;
        }
    RecordProperty("levels_planned", total);
    RecordProperty("levels_missing", missing);
    std::printf("[ INFO ] %d of %d planned levels have no .tmj file yet\n", missing, total);
    SUCCEED();
}
