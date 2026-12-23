// Checks the reachability checker itself on tiny hand-drawn maps.
#include "Reachability.hpp"

#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace pp::test {
namespace {

TileGrid grid(const std::vector<std::string>& rows) {
    TileGrid g;
    g.width = static_cast<int>(rows.front().size());
    g.height = static_cast<int>(rows.size());
    for (const std::string& row : rows)
        for (const char c : row)
            g.solid.push_back(c == '#');
    return g;
}

// Ground along the bottom, with a thin floating ledge `up` tiles above it on the right.
bool climbsLedge(int up, bool boots) {
    std::vector<std::string> rows(12, std::string(8, '.'));
    rows[11] = "########";
    rows[static_cast<std::size_t>(11 - up)] = "....####";
    return reachableCells(grid(rows), {0, 10}, boots).count({4, 10 - up}) > 0;
}

// Two floors separated by a pit of `width` tiles.
bool crossesPit(int width, bool boots) {
    const std::string floor = "####" + std::string(static_cast<std::size_t>(width), '.') + "####";
    const std::string air(floor.size(), '.');
    const auto seen =
        reachableCells(grid({air, air, air, air, air, air, air, floor}), {0, 6}, boots);
    return seen.count({4 + width, 6}) > 0;
}

TEST(Reachability, ASingleJumpClimbsThreeTilesAndBootsFive) {
    EXPECT_TRUE(climbsLedge(3, false));
    EXPECT_FALSE(climbsLedge(4, false));
    EXPECT_TRUE(climbsLedge(5, true));
    EXPECT_FALSE(climbsLedge(8, true));
}

TEST(Reachability, RejectsAnImpossiblyWidePit) {
    EXPECT_TRUE(crossesPit(4, false));
    EXPECT_FALSE(crossesPit(12, false));
    EXPECT_FALSE(crossesPit(16, true));
}

TEST(Reachability, AFullHeightWallBlocksTheWay) {
    const auto seen = reachableCells(grid({"...#...", "...#...", "...#...", "...#...", "#######"}),
                                     {0, 3}, false);
    EXPECT_EQ(seen.count({4, 3}), 0u);
}

} // namespace
} // namespace pp::test
