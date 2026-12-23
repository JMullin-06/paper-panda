#pragma once
// A rough "can the player get there at all?" check over a level's solid tiles, using the jump
// numbers in PlayerConfig. It is deliberately generous (no momentum, any open route under the
// jump's apex counts, and one sheer wall can be climbed), so it catches impossible gaps and ledges
// but does not prove that a jump is comfortable. The scripted LevelNTest routes cover that with
// real physics.
#include "gameplay/PlayerConfig.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

namespace pp::test {

struct Cell {
    int col, row; // the tile the player's feet are in
    auto operator<=>(const Cell&) const = default;
};

struct TileGrid {
    int width = 0, height = 0;
    std::vector<char> solid; // width*height, row-major
    float tile = 32.f;

    // Same rule as Level: the sides and top are walls, below the map is open air.
    bool isSolid(int c, int r) const {
        if (c < 0 || c >= width || r < 0)
            return true;
        return r < height && solid[static_cast<std::size_t>(r * width + c)] != 0;
    }
};

// Every cell the player can stand on (or, with Jump Boots, cling to) starting from `start`.
inline std::set<Cell> reachableCells(const TileGrid& g, Cell start, bool boots) {
    const PlayerConfig cfg;
    constexpr float kGravity = 1800.f; // PlayerConfig's jump numbers assume this
    const auto apex = [](float v) { return v * v / (2.f * kGravity); };

    const auto stands = [&](int c, int r) { return g.isSolid(c, r + 1); };
    // Only real tiles can be clung to, not the map's outer edge.
    const auto face = [&](int c, int r) { return c >= 0 && c < g.width && g.isSolid(c, r); };
    const auto clings = [&](int c, int r) {
        return boots && !stands(c, r) && r >= 0 && (face(c - 1, r) || face(c + 1, r));
    };

    std::set<Cell> seen{start};
    std::vector<Cell> todo{start};
    while (!todo.empty()) {
        const Cell from = todo.back();
        todo.pop_back();

        const bool wall = clings(from.col, from.row);
        const float first = wall ? cfg.wallJumpSpeedY : cfg.jumpSpeed;
        const float second = boots ? cfg.doubleJumpSpeed : 0.f;
        const float maxRise = apex(first) + apex(second);
        const float riseTime = (first + second) / kGravity;
        const int top = from.row - static_cast<int>(maxRise / g.tile);

        // Flood the open air that can be passed through without rising above the apex.
        std::set<Cell> air{from};
        std::vector<Cell> frontier{from};
        while (!frontier.empty()) {
            const Cell at = frontier.back();
            frontier.pop_back();
            const float rise = static_cast<float>(from.row - at.row) * g.tile; // negative: a drop
            const float fallTime =
                std::sqrt(2.f * std::max(0.f, maxRise - rise) / (kGravity * cfg.fallGravityScale));
            const float reach = cfg.sprintSpeed * (riseTime + fallTime) + 2.f * cfg.bodyRadius;
            const float gap =
                static_cast<float>(std::max(0, std::abs(at.col - from.col) - 1)) * g.tile;
            if (gap > reach)
                continue;

            if ((stands(at.col, at.row) || clings(at.col, at.row)) && seen.insert(at).second)
                todo.push_back(at);

            for (const Cell next : {Cell{at.col - 1, at.row}, Cell{at.col + 1, at.row},
                                    Cell{at.col, at.row - 1}, Cell{at.col, at.row + 1}}) {
                if (next.row < top || next.row >= g.height || g.isSolid(next.col, next.row))
                    continue;
                if (air.insert(next).second)
                    frontier.push_back(next);
            }
        }
    }
    return seen;
}

} // namespace pp::test
