#include "hub/TimeOfDay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <gtest/gtest.h>

namespace pp::hub {
namespace {

Lighting at(double seconds) {
    TimeOfDay clock;
    clock.setTime(seconds);
    return clock.lighting();
}

DayPhase phaseAt(double seconds) {
    TimeOfDay clock;
    clock.setTime(seconds);
    return clock.phase();
}

int gap(SDL_Color a, SDL_Color b) {
    return std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b),
                     std::abs(a.a - b.a)});
}

TEST(TimeOfDay, StartsInFullDaylight) {
    const TimeOfDay clock;
    EXPECT_EQ(clock.phase(), DayPhase::Day);
    EXPECT_EQ(clock.lighting().ambient.r, 255);
    EXPECT_EQ(clock.lighting().ambient.b, 255);
    EXPECT_EQ(clock.lighting().sky.a, 0);
    EXPECT_FLOAT_EQ(clock.lighting().lamps, 0.f);
}

TEST(TimeOfDay, FourMinutesOfDayTwoOfSunsetFourOfNight) {
    EXPECT_EQ(phaseAt(239.9), DayPhase::Day);
    EXPECT_EQ(phaseAt(240.0), DayPhase::Sunset);
    EXPECT_EQ(phaseAt(359.9), DayPhase::Sunset);
    EXPECT_EQ(phaseAt(360.0), DayPhase::Night);
    EXPECT_EQ(phaseAt(599.9), DayPhase::Night);
}

TEST(TimeOfDay, LoopsEveryTenMinutes) {
    TimeOfDay clock;
    for (int i = 0; i < 601 * 60; ++i)
        clock.advance(1.0 / 60.0);
    EXPECT_NEAR(clock.time(), 1.0, 1e-6);
    EXPECT_EQ(clock.phase(), DayPhase::Day);
}

TEST(TimeOfDay, TheLightNeverJumps) {
    Lighting last = at(0.0);
    for (int i = 1; i <= 6000; ++i) { // every tenth of a second, over the loop point too
        const Lighting now = at(i * 0.1);
        ASSERT_LE(gap(now.ambient, last.ambient), 3) << i * 0.1;
        ASSERT_LE(gap(now.sky, last.sky), 3) << i * 0.1;
        ASSERT_LE(std::abs(now.lamps - last.lamps), 0.01f) << i * 0.1;
        ASSERT_LE(std::abs(now.shadowLength - last.shadowLength), 0.01f) << i * 0.1;
        last = now;
    }
}

TEST(TimeOfDay, LanternsComeOnThroughSunsetAndBurnAllNight) {
    EXPECT_FLOAT_EQ(at(120).lamps, 0.f);
    EXPECT_FLOAT_EQ(at(300).lamps, 0.5f);
    EXPECT_LT(at(260).lamps, at(340).lamps);
    EXPECT_FLOAT_EQ(at(360).lamps, 1.f);
    EXPECT_FLOAT_EQ(at(560).lamps, 1.f);
}

TEST(TimeOfDay, SunsetIsWarmWithLongShadowsAndNightIsBlueAndDark) {
    const Lighting day = at(0), sunset = at(300), night = at(450);
    EXPECT_GT(sunset.ambient.r, sunset.ambient.b);
    EXPECT_GT(sunset.sky.r, sunset.sky.b);
    EXPECT_GT(sunset.shadowLength, day.shadowLength * 3.f);
    EXPECT_GT(sunset.shadow.r, sunset.shadow.b);
    EXPECT_GT(night.ambient.b, night.ambient.r);
    EXPECT_GT(night.sky.b, night.sky.r);
    EXPECT_LT(night.ambient.r, 100);
}

TEST(TimeOfDay, NextPhaseStepsRoundAllThree) {
    TimeOfDay clock;
    for (const DayPhase wanted : {DayPhase::Sunset, DayPhase::Night, DayPhase::Day}) {
        clock.nextPhase();
        EXPECT_EQ(clock.phase(), wanted) << phaseName(wanted);
    }
}

} // namespace
} // namespace pp::hub
