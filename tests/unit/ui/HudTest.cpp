// Unit: HUD text.
#include "ui/Hud.hpp"

#include <gtest/gtest.h>

using namespace pp;

TEST(Hud, CountersArePlainNumbers) {
    EXPECT_EQ(counterText(0), "0");
    EXPECT_EQ(counterText(3), "3");
    EXPECT_EQ(counterText(1234), "1234");
}
