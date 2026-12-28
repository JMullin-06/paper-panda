// The shipped HUB as a town: roads join its places, its props stay out of the way, and
// nothing on it belongs to an adventure island.
#include "TestSupport.hpp"
#include "hub/HubSession.hpp"
#include "world/TiledMap.hpp"

#include <algorithm>
#include <gtest/gtest.h>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace pp::hub {
namespace {

constexpr float kTile = 32.f;
constexpr int kRoad = 3;
// Brick road, square, pier, walkway, doorstep, stairs and the square's frame.
const std::set<int> kPaved{kRoad, 4, 7, 9, 10, 11, 12};

bool overlap(const SDL_FRect& a, const SDL_FRect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

class HubTown : public ::testing::Test {
  protected:
    TiledMap map = TiledMap::load(test::assetPath("hub/hub.tmj"));

    int ground(int col, int row) const {
        return static_cast<int>(
            map.tileLayers.front().gids[static_cast<std::size_t>(row * map.width + col)]);
    }
    std::vector<TiledObject> ofType(const std::string& type) const {
        std::vector<TiledObject> out;
        for (const TiledObject& o : map.objects)
            if (o.type == type)
                out.push_back(o);
        return out;
    }
};

TEST_F(HubTown, PavedRoutesLeadFromTheSpawnToEveryPlace) {
    std::set<std::pair<int, int>> seen{{18, 13}};
    std::vector<std::pair<int, int>> todo{{18, 13}};
    ASSERT_TRUE(kPaved.count(ground(18, 13)));
    while (!todo.empty()) {
        const auto [c, r] = todo.back();
        todo.pop_back();
        for (const auto& [dc, dr] :
             {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const std::pair<int, int> n{c + dc, r + dr};
            if (n.first >= 0 && n.first < map.width && n.second >= 0 && n.second < map.height &&
                kPaved.count(ground(n.first, n.second)) && seen.insert(n).second)
                todo.push_back(n);
        }
    }
    for (const Place place : kPlaces) {
        const auto landmarks = ofType("Landmark");
        const auto it = std::find_if(landmarks.begin(), landmarks.end(),
                                     [&](const auto& o) { return o.name == mapName(place); });
        ASSERT_NE(it, landmarks.end());
        EXPECT_TRUE(std::any_of(seen.begin(), seen.end(), [&](const auto& t) {
            const SDL_FPoint feet{(t.first + .5f) * kTile, (t.second + .5f) * kTile};
            return gapTo(feet, it->bounds) <= kReach;
        })) << mapName(place);
    }
}

TEST_F(HubTown, PropsLeaveEverySideOfEveryLandmarkFree) {
    for (const TiledObject& prop : ofType("Prop"))
        for (const TiledObject& mark : ofType("Landmark")) {
            const SDL_FRect m = mark.bounds;
            const SDL_FRect around{m.x - kReach, m.y - kReach, m.w + 2 * kReach, m.h + 2 * kReach};
            EXPECT_FALSE(SDL_HasRectIntersectionFloat(&prop.bounds, &around))
                << prop.name << " at " << prop.bounds.x << "," << prop.bounds.y << " / "
                << mark.name;
        }
}

TEST_F(HubTown, PropsDoNotStandInOneAnother) {
    const auto props = ofType("Prop");
    for (std::size_t i = 0; i < props.size(); ++i)
        for (std::size_t j = i + 1; j < props.size(); ++j)
            EXPECT_FALSE(overlap(props[i].bounds, props[j].bounds)) // touching is fine
                << props[i].name << " / " << props[j].name << " at " << props[j].bounds.x << ","
                << props[j].bounds.y;
}

TEST_F(HubTown, NothingStandsAcrossAStreet) {
    for (const TiledObject& prop : ofType("Prop")) {
        const SDL_FRect b = prop.bounds;
        for (int r = static_cast<int>(b.y / kTile); r * kTile < b.y + b.h; ++r)
            for (int c = static_cast<int>(b.x / kTile); c * kTile < b.x + b.w; ++c)
                EXPECT_NE(ground(c, r), kRoad) << prop.name << " at " << b.x << "," << b.y;
    }
}

TEST_F(HubTown, TheHousesFaceSouthIntoTown) {
    int houses = 0;
    for (const TiledObject& prop : ofType("Prop")) {
        if (prop.name.rfind("house", 0) != 0)
            continue;
        ++houses;
        EXPECT_EQ(prop.properties.getString("faces"), "south");
        EXPECT_LT(prop.bounds.y, map.height * kTile * 0.5f) << "so the middle is south of it";
    }
    EXPECT_EQ(houses, 2);
}

TEST_F(HubTown, NoLargeStretchOfTownIsBare) {
    // Every 5x5 window inside the mountains has more than one kind of ground.
    for (int r = 2; r + 5 <= 20; ++r)
        for (int c = 7; c + 5 <= 30; ++c) {
            std::set<int> kinds;
            for (int y = r; y < r + 5; ++y)
                for (int x = c; x < c + 5; ++x)
                    kinds.insert(ground(x, y));
            EXPECT_GT(kinds.size(), 1u) << c << "," << r;
        }
}

TEST_F(HubTown, UsesOnlyItsOwnArt) {
    ASSERT_EQ(map.tilesets.size(), 1u);
    for (const TiledObject& o : map.objects)
        EXPECT_EQ(o.name.find("bamboo"), std::string::npos) << o.name;
}

} // namespace
} // namespace pp::hub
