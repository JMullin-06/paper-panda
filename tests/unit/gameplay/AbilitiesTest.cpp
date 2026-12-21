#include "gameplay/Abilities.hpp"

#include <gtest/gtest.h>

using pp::Abilities;

TEST(Abilities, StartsWithNothingUnlocked) {
    const Abilities a;
    EXPECT_FALSE(a.sword);
    EXPECT_FALSE(a.doubleJump);
    EXPECT_FALSE(a.boomerang);
}

class AbilityIds : public ::testing::TestWithParam<const char*> {};

TEST_P(AbilityIds, UnlockReturnsTrueOnceThenFalse) {
    Abilities a;
    EXPECT_FALSE(a.has(GetParam()));
    EXPECT_TRUE(a.unlock(GetParam()));   // locked -> unlocked
    EXPECT_TRUE(a.has(GetParam()));
    EXPECT_FALSE(a.unlock(GetParam()));  // already unlocked: no change reported
    EXPECT_TRUE(a.has(GetParam()));
}

TEST_P(AbilityIds, IsKnown) { EXPECT_TRUE(Abilities::isKnown(GetParam())); }

TEST_P(AbilityIds, UnlockingOneLeavesTheOthersLocked) {
    Abilities a;
    a.unlock(GetParam());
    int unlocked = 0;
    for (const char* id : {"sword", "doubleJump", "boomerang"}) unlocked += a.has(id) ? 1 : 0;
    EXPECT_EQ(unlocked, 1);
}

INSTANTIATE_TEST_SUITE_P(All, AbilityIds, ::testing::Values("sword", "doubleJump", "boomerang"));

class UnknownAbilityIds : public ::testing::TestWithParam<const char*> {};

TEST_P(UnknownAbilityIds, AreRejectedWithoutSideEffects) {
    Abilities a;
    EXPECT_FALSE(Abilities::isKnown(GetParam()));
    EXPECT_FALSE(a.has(GetParam()));
    EXPECT_FALSE(a.unlock(GetParam()));
    EXPECT_FALSE(a.sword);
    EXPECT_FALSE(a.doubleJump);
    EXPECT_FALSE(a.boomerang);
}

// Ids are case-sensitive and exact-match: near misses must not unlock anything.
INSTANTIATE_TEST_SUITE_P(Boundary, UnknownAbilityIds,
                         ::testing::Values("", "Sword", "SWORD", "double_jump", "doublejump", " sword",
                                           "sword ", "swordx", "wallJump"));
