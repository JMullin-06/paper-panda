// The shipped HUB map: everywhere you should get to, and nowhere you shouldn't.
#include "hub/HubSession.hpp"

#include "Headless.hpp"
#include "TestSupport.hpp"

#include <cmath>
#include <gtest/gtest.h>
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

    std::unique_ptr<HubSession> hub;
};

TEST_F(HubMap, EveryDestinationCanBeWalkedTo) {
    const SDL_FPoint s = hub->walker().feet();
    const auto cells = walkable();
    for (const char* name : {"monument", "colosseum", "shop", "ancient", "boat"}) {
        const auto d = hub->destination(name);
        ASSERT_TRUE(d) << name;
        bool reached = false;
        for (const auto& [i, j] : cells)
            reached = reached || std::hypot(s.x + 4.f * static_cast<float>(i) - d->x,
                                            s.y + 4.f * static_cast<float>(j) - d->y) < 8.f;
        EXPECT_TRUE(reached) << name;
    }
}

TEST_F(HubMap, EachDestinationOffersItsOwnPlaceAndTheSpawnOffersNone) {
    EXPECT_FALSE(hub->placeInReach());
    for (const Place place : kPlaces) {
        hub->walker().teleport(*hub->destination(mapName(place)));
        EXPECT_EQ(hub->placeInReach(), place) << mapName(place);
    }
}

TEST_F(HubMap, TheShoreKeepsYouOnTheIsland) {
    const SDL_FPoint s = hub->walker().feet();
    for (const auto& [i, j] : walkable()) {
        const float x = s.x + 4.f * static_cast<float>(i), y = s.y + 4.f * static_cast<float>(j);
        ASSERT_GT(x, 32.f);
        ASSERT_LT(x, hub->widthPx() - 32.f);
        ASSERT_GT(y, 32.f);
        ASSERT_LT(y, hub->heightPx() - 32.f);
    }
}

TEST_F(HubMap, TheMonumentIsSolid) {
    test::ScriptedInput keys;
    const SDL_FPoint start = hub->walker().feet();
    keys.press(SDL_SCANCODE_UP); // arrows walk as well as WASD
    for (int i = 0; i < 180; ++i) {
        hub->update(keys.input(), test::kDt);
        keys.endTick();
    }
    EXPECT_LT(hub->walker().feet().y, start.y);
    EXPECT_GT(hub->walker().feet().y, 15.f * 32.f) << "stopped at the plinth";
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
