#include "input/AttackInput.hpp"

#include <gtest/gtest.h>

#include <cmath>

namespace pp {
namespace {

class AttackInputTest : public ::testing::Test {
  protected:
    void key(SDL_Scancode sc, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = sc;
        keys.processEvent(e);
    }
    void tick() {
        attack.update(keys);
        keys.endTick();
    }

    InputManager keys;
    AttackInput attack;
};

TEST_F(AttackInputTest, ArrowsAimAllEightWaysAtUnitLength) {
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            if (x == 0 && y == 0)
                continue;
            const SDL_FPoint d = Aim{x, y}.direction();
            EXPECT_NEAR(std::hypot(d.x, d.y), 1.f, 1e-5f) << x << "," << y;
        }
    }
    key(SDL_SCANCODE_UP, true);
    key(SDL_SCANCODE_LEFT, true);
    tick();
    EXPECT_EQ(attack.aim(), (Aim{-1, -1}));
}

TEST_F(AttackInputTest, HoldingDoesNotCountAsANewPress) {
    key(SDL_SCANCODE_RIGHT, true);
    tick();
    EXPECT_TRUE(attack.pressed().any());
    tick();
    EXPECT_FALSE(attack.pressed().any());
    EXPECT_EQ(attack.held(), (Aim{1, 0}));
}

TEST_F(AttackInputTest, TheLastOfTwoOppositeKeysWins) {
    key(SDL_SCANCODE_LEFT, true);
    tick();
    key(SDL_SCANCODE_RIGHT, true);
    tick();
    EXPECT_EQ(attack.held(), (Aim{1, 0}));
    key(SDL_SCANCODE_RIGHT, false);
    tick();
    EXPECT_EQ(attack.held(), (Aim{-1, 0})); // still holding the first
}

TEST_F(AttackInputTest, PressesAFewTicksApartMergeIntoADiagonal) {
    key(SDL_SCANCODE_UP, true);
    tick();
    Aim chord = attack.aim();
    key(SDL_SCANCODE_UP, false); // a quick tap still counts
    tick();
    key(SDL_SCANCODE_RIGHT, true);
    tick();
    chord.merge(attack.pressed());
    EXPECT_EQ(chord, (Aim{1, -1}));
}

TEST_F(AttackInputTest, ATapShorterThanATickIsNotLost) {
    key(SDL_SCANCODE_DOWN, true);
    key(SDL_SCANCODE_DOWN, false);
    tick();
    EXPECT_EQ(attack.aim(), (Aim{0, 1}));
}

} // namespace
} // namespace pp
