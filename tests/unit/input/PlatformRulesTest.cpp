// Unit: which keys a browser keeps for itself.
#include "platform/Platform.hpp"

#include <gtest/gtest.h>

using pp::platform::isBrowserKey;

TEST(PlatformRules, ModifiersAndFunctionKeysBelongToTheBrowser) {
    for (const SDL_Scancode sc :
         {SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL, SDL_SCANCODE_LALT, SDL_SCANCODE_RALT,
          SDL_SCANCODE_LGUI, SDL_SCANCODE_RGUI, SDL_SCANCODE_F1, SDL_SCANCODE_F12})
        EXPECT_TRUE(isBrowserKey(sc)) << sc;
}

TEST(PlatformRules, ShiftAndOrdinaryKeysStayBindable) {
    for (const SDL_Scancode sc : {SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_SPACE,
                                  SDL_SCANCODE_W, SDL_SCANCODE_UP, SDL_SCANCODE_P})
        EXPECT_FALSE(isBrowserKey(sc)) << sc;
}

TEST(PlatformRules, OnlyTheBrowserAddsAPauseKey) {
    EXPECT_EQ(pp::platform::desktopRules().extraPauseKey, SDL_SCANCODE_UNKNOWN);
    EXPECT_TRUE(pp::platform::desktopRules().ownsWindow);
    EXPECT_EQ(pp::platform::browserRules().extraPauseKey, SDL_SCANCODE_P);
    EXPECT_FALSE(pp::platform::browserRules().ownsWindow);
}
