#include "gameplay/TrainingDummy.hpp"

#include <gtest/gtest.h>

using namespace pp;

namespace {
Hit hit(int damage, std::uint32_t id) { return Hit{damage, {0.f, 0.f}, id}; }
}  // namespace

TEST(TrainingDummy, EachAcceptedHitShowsItsDamageNumber) {
    TrainingDummy d({100.f, 200.f});
    ASSERT_TRUE(d.takeHit(hit(10, 1)));
    ASSERT_TRUE(d.takeHit(hit(18, 2)));
    ASSERT_EQ(d.popups().size(), 2u);
    EXPECT_EQ(d.popups()[0].amount, 10);
    EXPECT_EQ(d.popups()[1].amount, 18);
}

TEST(TrainingDummy, TheSameSwingOnlyCountsOnce) {
    TrainingDummy d({0.f, 0.f});
    EXPECT_TRUE(d.takeHit(hit(10, 7)));
    EXPECT_FALSE(d.takeHit(hit(10, 7)));
    EXPECT_EQ(d.popups().size(), 1u);
}

TEST(TrainingDummy, NumbersFadeAwayAfterAFewMoments) {
    TrainingDummy d({0.f, 0.f});
    d.takeHit(hit(10, 1));
    d.update(0.3f);
    EXPECT_EQ(d.popups().size(), 1u);
    d.update(1.0f);
    EXPECT_TRUE(d.popups().empty());
}

TEST(TrainingDummy, SuccessiveNumbersAreSpreadSidewaysSoTheyDoNotOverlap) {
    TrainingDummy d({0.f, 0.f});
    d.takeHit(hit(10, 1));
    d.takeHit(hit(10, 2));
    EXPECT_NE(d.popups()[0].xOffset, d.popups()[1].xOffset);
}

TEST(TrainingDummy, DummyDiesRespawnsAndKeepsWorking) {
    TrainingDummy d({0.f, 0.f});
    for (std::uint32_t i = 1; i <= 6; ++i) d.takeHit(hit(10, i));  // 60 HP
    EXPECT_TRUE(d.dead());
    d.update(2.1f);
    EXPECT_FALSE(d.dead());
    EXPECT_TRUE(d.takeHit(hit(10, 99)));
}
