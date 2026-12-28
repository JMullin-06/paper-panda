#include "ui/Transition.hpp"

#include <gtest/gtest.h>

using pp::Transition;

TEST(Transition, IsIdleUntilStarted) {
    const Transition t;
    EXPECT_FALSE(t.active());
    EXPECT_FLOAT_EQ(t.cover(), 0.f);
}

TEST(Transition, ClearsOverItsDurationAndStaysClear) {
    Transition t;
    t.start();
    EXPECT_FLOAT_EQ(t.cover(), 1.f);
    t.update(Transition::kDuration * 0.5f);
    EXPECT_NEAR(t.cover(), 0.5f, 1e-5f);
    t.update(1.f);
    EXPECT_FALSE(t.active());
    EXPECT_FLOAT_EQ(t.cover(), 0.f);
}
