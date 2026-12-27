// The shipped HUB map: everywhere you should get to, and nowhere you shouldn't.
#include "hub/HubSession.hpp"

#include "Headless.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

namespace pp::hub {
namespace {

class HubMap : public test::HeadlessTest {
  protected:
    void SetUp() override {
        std::filesystem::current_path(test::assetPath("").parent_path().parent_path());
        hub = std::make_unique<HubSession>(renderer(), "assets/hub/hub.tmj");
    }
    void TearDown() override {
        hub.reset(); // before the renderer
    }

    // Every spot the panda can walk to, on a 4 px lattice from the spawn.
    std::set<std::pair<int, int>> walkable() const {
        const SDL_FPoint s = hub->walker().feet();
        std::set<std::pair<int, int>> seen{{0, 0}};
        std::vector<std::pair<int, int>> todo{{0, 0}};
        while (!todo.empty()) {
            const auto [i, j] = todo.back();
            todo.pop_back();
            for (const auto& [di, dj] :
                 {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                const std::pair<int, int> next{i + di, j + dj};
                const SDL_FPoint p{s.x + 4.f * static_cast<float>(next.first),
                                   s.y + 4.f * static_cast<float>(next.second)};
                if (!seen.count(next) && !hub->blocked(TopDownWalker::footprint(p))) {
                    seen.insert(next);
                    todo.push_back(next);
                }
            }
        }
        return seen;
    }

    std::vector<SDL_FPoint> walkableSpots() const {
        const SDL_FPoint s = hub->walker().feet();
        std::vector<SDL_FPoint> out;
        for (const auto& [i, j] : walkable())
            out.push_back({s.x + 4.f * static_cast<float>(i), s.y + 4.f * static_cast<float>(j)});
        return out;
    }
    // What the HUB offers with the panda standing at `feet`.
    std::optional<Place> placeAt(SDL_FPoint feet) const {
        const SDL_FPoint was = hub->walker().feet();
        hub->walker().teleport(feet);
        const auto place = hub->placeInReach();
        hub->walker().teleport(was);
        return place;
    }

    std::unique_ptr<HubSession> hub;
};

constexpr float kTile = 32.f;

TEST_F(HubMap, IsACompactTown) {
    EXPECT_FLOAT_EQ(hub->widthPx(), 32 * kTile);
    EXPECT_FLOAT_EQ(hub->heightPx(), 22 * kTile);
}

TEST_F(HubMap, TheLandmarksStandAroundTheMonumentAndTheColosseumIsLargest) {
    const auto centre = [&](const char* name) {
        const SDL_FRect a = *hub->landmark(name);
        return SDL_FPoint{a.x + a.w * 0.5f, a.y + a.h * 0.5f};
    };
    const SDL_FPoint middle = centre("monument");
    EXPECT_LT(centre("colosseum").y, middle.y - 3 * kTile);
    EXPECT_GT(centre("ancient").y, middle.y + 3 * kTile);
    EXPECT_GT(centre("shop").x, middle.x + 3 * kTile);
    EXPECT_LT(centre("boat").x, middle.x - 10 * kTile);
    const auto area = [&](const char* name) {
        const SDL_FRect a = *hub->landmark(name);
        return a.w * a.h;
    };
    for (const char* other : {"shop", "ancient", "boat", "monument"})
        EXPECT_GT(area("colosseum"), 2.f * area(other)) << other;
}

TEST_F(HubMap, EveryPlaceCanBeUsedFromEveryAccessibleSide) {
    enum Side { North, South, West, East };
    std::map<Place, std::set<Side>> used;
    for (const SDL_FPoint p : walkableSpots()) {
        const SDL_FRect body = TopDownWalker::footprint(p);
        for (const Place place : kPlaces) {
            const SDL_FRect a = *hub->landmark(mapName(place));
            if (gapTo(p, a) > kReach)
                continue;
            // Anywhere within reach offers this place, whichever side it is.
            ASSERT_EQ(placeAt(p), place) << mapName(place) << " at " << p.x << "," << p.y;
            if (body.x < a.x + a.w && body.x + body.w > a.x)
                used[place].insert(body.y < a.y ? North : South);
            if (body.y < a.y + a.h && body.y + body.h > a.y)
                used[place].insert(body.x < a.x ? West : East);
        }
    }
    const std::set<Side> all{North, South, West, East};
    EXPECT_EQ(used[Place::Colosseum], all);
    EXPECT_EQ(used[Place::Shop], all);
    EXPECT_EQ(used[Place::Ancient], all);
    // Open water lies west of the boat.
    EXPECT_EQ(used[Place::Boat], (std::set<Side>{North, South, East}));
}

TEST_F(HubMap, EveryBuildingCanBeWalkedRightAround) {
    const auto spots = walkableSpots();
    for (const char* name : {"monument", "colosseum", "shop", "ancient"}) {
        const SDL_FRect a = *hub->landmark(name);
        const float cx = a.x + a.w * 0.5f, cy = a.y + a.h * 0.5f;
        for (const SDL_FPoint want :
             {SDL_FPoint{cx, a.y - 2.f}, SDL_FPoint{cx, a.y + a.h + 12.f},
              SDL_FPoint{a.x - 11.f, cy}, SDL_FPoint{a.x + a.w + 11.f, cy}}) {
            EXPECT_TRUE(std::any_of(
                spots.begin(), spots.end(),
                [&](SDL_FPoint p) { return std::hypot(p.x - want.x, p.y - want.y) < 6.f; }))
                << name << " near " << want.x << "," << want.y;
        }
    }
}

TEST_F(HubMap, NoTwoPlacesShareGround) {
    for (float y = 0.f; y <= hub->heightPx(); y += 2.f) {
        for (float x = 0.f; x <= hub->widthPx(); x += 2.f) {
            int inReach = 0;
            for (const Place place : kPlaces)
                inReach += gapTo({x, y}, *hub->landmark(mapName(place))) <= kReach ? 1 : 0;
            ASSERT_LE(inReach, 1) << x << "," << y;
        }
    }
}

TEST_F(HubMap, TheSpawnOffersNoPlace) {
    EXPECT_FALSE(hub->placeInReach());
}

TEST_F(HubMap, MountainsEncloseTheTownAndThePortIsTheOnlyWayWest) {
    for (const SDL_FPoint p : walkableSpots()) {
        ASSERT_GE(p.y, 2 * kTile) << p.x;
        ASSERT_LE(p.y, 20 * kTile) << p.x;
        ASSERT_LE(p.x, 30 * kTile) << p.y;
        ASSERT_GE(p.x, 1 * kTile) << p.y;
        if (p.x < 7 * kTile) { // past the town: only the gap and the pier
            ASSERT_GE(p.y, 9 * kTile) << p.x;
            ASSERT_LE(p.y, 13 * kTile) << p.x;
        }
    }
    // Solid from the map's edge to the town on the north, south and east.
    for (float x = 7 * kTile; x < 30 * kTile; x += kTile) {
        EXPECT_TRUE(hub->blocked({x + 8.f, 40.f, 4.f, 4.f}));
        EXPECT_TRUE(hub->blocked({x + 8.f, 660.f, 4.f, 4.f}));
    }
    for (float y = 2 * kTile; y < 20 * kTile; y += kTile)
        EXPECT_TRUE(hub->blocked({970.f, y + 8.f, 4.f, 4.f}));
}

TEST_F(HubMap, ThePortReachesTheBoat) {
    const auto spots = walkableSpots();
    EXPECT_TRUE(std::any_of(spots.begin(), spots.end(), [](SDL_FPoint p) {
        return p.x < 2 * kTile;
    })) << "the pier runs out alongside the boat";
}

TEST_F(HubMap, TheMonumentIsSolid) {
    test::ScriptedInput keys;
    const SDL_FPoint start = hub->walker().feet();
    keys.press(SDL_SCANCODE_UP); // arrows walk as well as WASD
    for (int i = 0; i < 180; ++i) {
        hub->update(keys.input(), test::kDt);
        keys.endTick();
    }
    const SDL_FRect plinth = *hub->landmark("monument");
    EXPECT_LT(hub->walker().feet().y, start.y);
    EXPECT_GE(hub->walker().feet().y, plinth.y + plinth.h) << "stopped at the plinth";
}

TEST_F(HubMap, TheCameraNeverShowsPastTheMapEdge) {
    Camera cam(640.f, 360.f);
    cam.setBounds(hub->widthPx(), hub->heightPx());
    for (const SDL_FPoint p : {SDL_FPoint{0.f, 0.f}, SDL_FPoint{5000.f, 5000.f}}) {
        cam.snapTo(p.x, p.y);
        EXPECT_GE(cam.x(), 0.f);
        EXPECT_GE(cam.y(), 0.f);
        EXPECT_LE(cam.x() + cam.viewW(), hub->widthPx());
        EXPECT_LE(cam.y() + cam.viewH(), hub->heightPx());
    }
}

} // namespace
} // namespace pp::hub
