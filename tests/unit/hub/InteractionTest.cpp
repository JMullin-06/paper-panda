// Unit: which HUB place the panda can use from where it stands.
#include "hub/Interaction.hpp"

#include <gtest/gtest.h>

#include <vector>

using namespace pp::hub;

TEST(Interaction, APlaceIsUsableOnlyWithinReach) {
    const std::vector<PlacePoint> points{{Place::Shop, {100.f, 100.f}}};
    EXPECT_EQ(placeInReach({100.f, 100.f + kReach}, points), Place::Shop);
    EXPECT_FALSE(placeInReach({100.f, 101.f + kReach}, points));
}

TEST(Interaction, TheNearestPlaceWins) {
    const std::vector<PlacePoint> points{{Place::Shop, {0.f, 0.f}}, {Place::Boat, {40.f, 0.f}}};
    EXPECT_EQ(placeInReach({30.f, 0.f}, points), Place::Boat);
    EXPECT_EQ(placeInReach({10.f, 0.f}, points), Place::Shop);
}
