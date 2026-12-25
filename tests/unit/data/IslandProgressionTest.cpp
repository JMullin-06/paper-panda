// Plays through Island 1 on paper: each level must be finishable with the abilities earned so far,
// and every ability must be picked up before something needs it.
#include "Reachability.hpp"
#include "TestSupport.hpp"
#include "world/TiledMap.hpp"

#include <cstdio>
#include <gtest/gtest.h>
#include <map>
#include <set>
#include <string>

namespace pp::test {
namespace {

TiledMap level(int n) {
    char path[64];
    std::snprintf(path, sizeof path, "levels/bamboo_forest/level_%02d.tmj", n);
    return TiledMap::load(assetPath(path));
}

TileGrid solidsOf(const TiledMap& m) {
    TileGrid g;
    g.width = m.width;
    g.height = m.height;
    g.tile = static_cast<float>(m.tileWidth);
    g.solid.assign(static_cast<std::size_t>(m.width * m.height), 0);
    for (const TiledTileLayer& layer : m.tileLayers) {
        if (!layer.properties.getBool("solid"))
            continue;
        for (std::size_t i = 0; i < layer.gids.size(); ++i)
            if (layer.gids[i] != 0)
                g.solid[i] = 1;
    }
    // Crumbling platforms hold long enough to jump off, so count them as ground.
    for (const TiledObject& o : m.objects) {
        if (o.type != "CollapsingPlatform")
            continue;
        const int row = static_cast<int>(o.bounds.y / g.tile);
        for (int col = static_cast<int>(o.bounds.x / g.tile);
             col < static_cast<int>((o.bounds.x + o.bounds.w) / g.tile); ++col)
            g.solid[static_cast<std::size_t>(row * m.width + col)] = 1;
    }
    return g;
}

bool touches(const std::set<Cell>& cells, const TiledObject& o, float tile) {
    const auto at = [tile](float px) { return static_cast<int>(px / tile); };
    if (o.isPoint) // points mark where something's feet rest
        return cells.count({at(o.bounds.x), at(o.bounds.y - 1.f)}) > 0;
    for (const Cell& c : cells)
        if (c.col >= at(o.bounds.x) && c.col <= at(o.bounds.x + o.bounds.w - 1.f) &&
            c.row >= at(o.bounds.y) && c.row <= at(o.bounds.y + o.bounds.h - 1.f))
            return true;
    return false;
}

struct Result {
    bool exit = false;
    std::set<std::string> abilities; // carried in, plus any picked up on the way
};

// Gates count as open: the LevelNTest routes check that their levers work.
Result explore(const TiledMap& m, std::set<std::string> abilities) {
    const TileGrid g = solidsOf(m);
    Cell start{};
    for (const TiledObject& o : m.objects)
        if (o.type == "PlayerSpawn")
            start = {static_cast<int>(o.bounds.x / g.tile),
                     static_cast<int>((o.bounds.y - 1.f) / g.tile)};
    for (;;) {
        const auto cells = reachableCells(g, start, abilities.count("doubleJump") > 0);
        const std::size_t before = abilities.size();
        bool exit = false;
        for (const TiledObject& o : m.objects) {
            if (o.type == "AbilityPickup" && touches(cells, o, g.tile))
                abilities.insert(o.properties.getString("ability"));
            if (o.type == "LevelExit")
                exit = touches(cells, o, g.tile);
        }
        if (abilities.size() == before) // nothing new, so nothing more opens up
            return {exit, abilities};
    }
}

TEST(IslandProgression, EveryLevelCanBeFinishedWithTheAbilitiesEarnedSoFar) {
    std::set<std::string> abilities;
    for (int n = 1; n <= 5; ++n) {
        const TiledMap m = level(n);
        for (const TiledObject& o : m.objects) // the checker cannot model these yet
            ASSERT_TRUE(o.type != "MovingPlatform")
                << "level " << n;
        const Result r = explore(m, abilities);
        EXPECT_TRUE(r.exit) << "level " << n << ": the exit is out of reach";
        abilities = r.abilities;
    }
    EXPECT_EQ(abilities, (std::set<std::string>{"sword", "boomerang", "doubleJump"}));
}

TEST(IslandProgression, LevelsFourAndFiveCannotBeFinishedWithoutTheJumpBoots) {
    for (const int n : {4, 5}) {
        TiledMap m = level(n);
        std::erase_if(m.objects, [](const TiledObject& o) { return o.type == "AbilityPickup"; });
        EXPECT_FALSE(explore(m, {"sword", "boomerang"}).exit) << "level " << n;
    }
}

TEST(IslandProgression, EveryAbilityIsPickedUpBeforeItIsNeeded) {
    const std::map<std::string, std::string> needs = {
        {"Enemy", "sword"}, {"TrainingDummy", "sword"}, {"Boss", "sword"}, {"Switch", "boomerang"}};
    std::set<std::string> owned;
    std::map<std::string, int> pickups;
    for (int n = 1; n <= 5; ++n) {
        const TiledMap m = level(n);
        std::map<std::string, float> here; // ability -> x of its pickup in this level
        for (const TiledObject& o : m.objects)
            if (o.type == "AbilityPickup") {
                here[o.properties.getString("ability")] = o.bounds.x;
                ++pickups[o.properties.getString("ability")];
            }
        for (const TiledObject& o : m.objects) {
            const auto need = needs.find(o.type);
            if (need == needs.end() || owned.count(need->second))
                continue;
            const auto found = here.find(need->second);
            EXPECT_TRUE(found != here.end() && found->second < o.bounds.x)
                << "level " << n << ": " << o.type << " comes before the " << need->second;
        }
        for (const auto& [ability, x] : here)
            owned.insert(ability);
    }
    for (const auto& [ability, count] : pickups)
        EXPECT_EQ(count, 1) << ability << " should be handed out once";
}

TEST(IslandProgression, OnlyLevelFiveHasABossAndItHasAnArena) {
    for (int n = 1; n <= 5; ++n) {
        int bosses = 0, arenas = 0;
        for (const TiledObject& o : level(n).objects) {
            bosses += o.type == "Boss";
            arenas += o.type == "BossArena";
        }
        EXPECT_EQ(bosses, n == 5 ? 1 : 0) << "level " << n;
        EXPECT_EQ(arenas, bosses) << "level " << n;
    }
}

} // namespace
} // namespace pp::test
