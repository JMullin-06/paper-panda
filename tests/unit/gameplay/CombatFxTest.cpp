#include "render/CombatFx.hpp"

#include <cmath>
#include <gtest/gtest.h>

namespace pp {
namespace {

TEST(CombatFx, SlashStaysInsideTheStrikeAndPointsWhereYouAimInAllEightDirections) {
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            if (x == 0 && y == 0)
                continue;
            const StrikeArea area{{100.f, 100.f}, Aim{x, y}.direction(), 10.f, 54.f, 24.f};
            const auto points = fx::slashArc(area, 1, 1.f);
            ASSERT_GE(points.size(), 2u);
            for (const SDL_FPoint& p : points) {
                const float dx = p.x - 100.f, dy = p.y - 100.f;
                const float along = dx * area.dir.x + dy * area.dir.y;
                const float across = dy * area.dir.x - dx * area.dir.y;
                EXPECT_GT(along, area.from) << x << "," << y;
                EXPECT_LE(along, area.to) << x << "," << y;
                EXPECT_LE(std::fabs(across), area.halfWidth) << x << "," << y;
            }
        }
    }
}

TEST(CombatFx, SlashGrowsAndAlternateSwingsSweepTheOtherWay) {
    const StrikeArea area{{0.f, 0.f}, {1.f, 0.f}, 10.f, 54.f, 24.f};
    EXPECT_LT(fx::slashArc(area, 1, 0.05f).size(), fx::slashArc(area, 1, 0.5f).size());
    EXPECT_LT(fx::slashArc(area, 1, 0.5f).front().y, 0.f);
    EXPECT_GT(fx::slashArc(area, -1, 0.5f).front().y, 0.f);
}

TEST(CombatFx, HitSparksFollowTheKnockback) {
    EXPECT_FLOAT_EQ(fx::hitDirection({0.f, -200.f}).y, -1.f);
    EXPECT_FLOAT_EQ(fx::hitDirection({0.f, -200.f}).x, 0.f);
    EXPECT_FLOAT_EQ(fx::hitDirection({-50.f, 0.f}).x, -1.f);
    const SDL_FPoint diagonal = fx::hitDirection({100.f, 100.f});
    EXPECT_NEAR(std::hypot(diagonal.x, diagonal.y), 1.f, 1e-5f);
    EXPECT_FLOAT_EQ(fx::hitDirection({0.f, 0.f}).x, 1.f);
}

} // namespace
} // namespace pp
