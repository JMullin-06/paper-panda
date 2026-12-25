#include "hub/TopDownWalker.hpp"

#include <cmath>
#include <gtest/gtest.h>

namespace pp::hub {
namespace {

constexpr float kDt = 1.f / 60.f;
const TopDownWalker::Blocked kOpen = [](const SDL_FRect&) { return false; };

SDL_FPoint walk(TopDownWalker& w, int x, int y, int ticks, const TopDownWalker::Blocked& b) {
    for (int i = 0; i < ticks; ++i)
        w.update(kDt, x, y, b);
    return w.feet();
}

TEST(TopDownWalker, EveryDirectionIncludingDiagonalsCoversTheSameDistance) {
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            if (x == 0 && y == 0)
                continue;
            TopDownWalker w({500.f, 500.f});
            const SDL_FPoint p = walk(w, x, y, 60, kOpen);
            EXPECT_NEAR(std::hypot(p.x - 500.f, p.y - 500.f), TopDownWalker::kSpeed, 0.1f)
                << x << "," << y;
        }
    }
}

TEST(TopDownWalker, StopsFlushAtAWallAndSlidesAlongIt) {
    const TopDownWalker::Blocked wall = [](const SDL_FRect& r) { return r.x + r.w > 200.f; };
    TopDownWalker w({150.f, 300.f});
    const SDL_FPoint p = walk(w, 1, 1, 120, wall);
    EXPECT_NEAR(p.x + TopDownWalker::kHalfWidth, 200.f, 1.f);
    EXPECT_LE(p.x + TopDownWalker::kHalfWidth, 200.f);
    EXPECT_GT(p.y, 440.f) << "still moving down";
    walk(w, 1, 0, 10, wall);
    EXPECT_FALSE(w.moving()) << "no walking on the spot";
}

TEST(TopDownWalker, PicksFramesByDirection) {
    TopDownWalker w({0.f, 0.f});
    EXPECT_EQ(w.frame(), 0);
    w.update(kDt, 0, -1, kOpen);
    EXPECT_EQ(w.frame() / 3, 1);
    w.update(kDt, -1, 0, kOpen);
    EXPECT_EQ(w.frame() / 3, 2);
    EXPECT_TRUE(w.flipped());
    w.update(kDt, 0, 0, kOpen);
    EXPECT_EQ(w.frame(), 6) << "standing, still facing that way";
}

} // namespace
} // namespace pp::hub
