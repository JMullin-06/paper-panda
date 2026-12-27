// Unit: which HUB place the panda can use from where it stands.
#include "hub/Interaction.hpp"

#include <gtest/gtest.h>

#include <vector>

using namespace pp::hub;

namespace {
constexpr float kHalf = TopDownWalker::kHalfWidth;
constexpr float kDepth = TopDownWalker::kDepth;
constexpr SDL_FRect kShop{100.f, 100.f, 60.f, 40.f};

// Feet positions that leave a gap of `gap` px on each of the four sides.
std::vector<SDL_FPoint> around(const SDL_FRect& a, float gap) {
    return {{a.x + 30.f, a.y - gap},
            {a.x + 30.f, a.y + a.h + gap + kDepth},
            {a.x - gap - kHalf, a.y + 20.f},
            {a.x + a.w + gap + kHalf, a.y + 20.f}};
}
} // namespace

TEST(Interaction, APlaceReachesEquallyFarOnEverySide) {
    const std::vector<PlaceArea> areas{{Place::Shop, kShop}};
    for (const SDL_FPoint feet : around(kShop, kReach)) {
        EXPECT_FLOAT_EQ(gapTo(feet, kShop), kReach);
        EXPECT_EQ(placeInReach(feet, areas), Place::Shop) << feet.x << "," << feet.y;
    }
    for (const SDL_FPoint feet : around(kShop, kReach + 1.f))
        EXPECT_FALSE(placeInReach(feet, areas)) << feet.x << "," << feet.y;
}

TEST(Interaction, TheNearestPlaceWins) {
    const std::vector<PlaceArea> areas{{Place::Shop, {0.f, 0.f, 20.f, 20.f}},
                                       {Place::Boat, {60.f, 0.f, 20.f, 20.f}}};
    EXPECT_EQ(placeInReach({42.f, 15.f}, areas), Place::Boat);
    EXPECT_EQ(placeInReach({38.f, 15.f}, areas), Place::Shop);
}
