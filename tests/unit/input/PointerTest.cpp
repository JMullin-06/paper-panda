// Unit: what the input layer records about the cursor for one update step.
#include "input/InputManager.hpp"

#include <gtest/gtest.h>

using namespace pp;

namespace {

void button(InputManager& in, Uint32 type, Uint8 which, float x, float y) {
    SDL_Event e{};
    e.type = type;
    e.button.button = which;
    e.button.x = x;
    e.button.y = y;
    in.processEvent(e);
}

void wheel(InputManager& in, float amount) {
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.y = amount;
    in.processEvent(e);
}

} // namespace

TEST(PointerState, LeftButtonEdgesAreRecordedAndClearedEachTick) {
    InputManager in;
    button(in, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 10, 20);
    button(in, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 30, 40);
    EXPECT_TRUE(in.pointer().pressed && in.pointer().released);
    EXPECT_FLOAT_EQ(in.pointer().pressX, 10);
    EXPECT_FLOAT_EQ(in.pointer().releaseY, 40);
    in.endTick();
    EXPECT_FALSE(in.pointer().pressed || in.pointer().released || in.pointer().moved);
}

TEST(PointerState, RightAndMiddleButtonsAreIgnored) {
    InputManager in;
    button(in, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT, 10, 20);
    button(in, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_MIDDLE, 10, 20);
    EXPECT_FALSE(in.pointer().pressed);
}

TEST(PointerState, ClicksDoNotSurviveHitStop) {
    InputManager in;
    in.setHoldEdges(true);
    button(in, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 1, 1);
    in.endTick();
    EXPECT_FALSE(in.pointer().pressed);
}

TEST(PointerState, TrackpadFractionsAddUpToWholeSteps) {
    InputManager in;
    for (int i = 0; i < 3; ++i) wheel(in, 0.25f);
    EXPECT_EQ(in.pointer().wheel, 0);
    wheel(in, 0.25f);
    EXPECT_EQ(in.pointer().wheel, 1);
}
