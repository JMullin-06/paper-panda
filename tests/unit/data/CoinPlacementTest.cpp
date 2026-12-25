// Coins over a gap must float high enough to be taken during a normal jump across it.
#include "TestSupport.hpp"
#include "world/TiledMap.hpp"

#include <gtest/gtest.h>

namespace pp::test {
namespace {

TEST(CoinPlacement, CoinsOverPitsAreOnTheJumpArc) {
    for (int n = 1; n <= 5; ++n) {
        const TiledMap m = TiledMap::load(assetPath("levels/bamboo_forest/level_0" + std::to_string(n) + ".tmj"));
        const TiledTileLayer& ground = m.tileLayers.front();
        const auto top = [&](int col) { // highest floor surface in the bottom two rows, or -1
            for (int row = m.height - 8; row < m.height; ++row)
                if (ground.gids[static_cast<std::size_t>(row * m.width + col)] != 0) return row * m.tileHeight;
            return -1;
        };
        for (const TiledObject& o : m.objects) {
            if (o.type != "Coin") continue;
            const int col = static_cast<int>(o.bounds.x) / m.tileWidth;
            bool solidBelow = false;
            for (int row = static_cast<int>(o.bounds.y) / m.tileHeight; row < m.height; ++row)
                solidBelow = solidBelow || ground.gids[static_cast<std::size_t>(row * m.width + col)] != 0;
            if (solidBelow) continue;
            int left = col;
            while (left > 0 && top(left) < 0) --left;
            if (top(left) >= 0) { // a crumbling-platform run has no floor row to measure from
                EXPECT_LE(o.bounds.y, static_cast<float>(top(left)) - 96.f) << "level " << n << " x=" << o.bounds.x;
            }
        }
    }
}

} // namespace
} // namespace pp::test
