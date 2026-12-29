#pragma once
#include "account/AccountService.hpp"
#include "save/SaveStorage.hpp"

#include <SDL3/SDL.h>

// What differs between the desktop game and the browser build. CMake compiles exactly one of
// PlatformNative.cpp or PlatformWeb.cpp, so game code needs no platform #ifdefs.
namespace pp::platform {

// What the game may assume about the screen and keyboard it runs on. Both sets are defined here,
// so native tests can run the real Game with the browser's rules.
struct Rules {
    // True: the game sizes its own window and chooses VSync. False: the page lays the game out,
    // and the browser paces the frames.
    bool ownsWindow = true;
    // True: keys the browser acts on itself can't be bound to an action.
    bool reservesBrowserKeys = false;
    // Pauses and goes back like Escape, unless the player has bound it to something.
    SDL_Scancode extraPauseKey = SDL_SCANCODE_UNKNOWN;
    // Unsaved progress is written after this long; 0: only at the game's usual save points.
    // A tab can be closed at any moment, with no chance to save on the way out.
    float autosaveSeconds = 0.f;
};

constexpr Rules desktopRules() { return {}; }
// Escape also leaves browser fullscreen, and the game may not see that press, hence P.
constexpr Rules browserRules() { return {false, true, SDL_SCANCODE_P, 2.f}; }

// Ctrl, Alt and Command/Windows start browser shortcuts (Ctrl+W closes the tab, and W is
// Move up), and the function keys reload, search and open developer tools.
constexpr bool isBrowserKey(SDL_Scancode sc) {
    return (sc >= SDL_SCANCODE_LCTRL && sc <= SDL_SCANCODE_RGUI && sc != SDL_SCANCODE_LSHIFT &&
            sc != SDL_SCANCODE_RSHIFT) ||
           (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12);
}

// Fullscreen where the page owns the window (Rules::ownsWindow is false). The page has its own
// button and the browser can leave fullscreen by itself, so the game asks instead of remembering.
class PageScreen {
  public:
    virtual ~PageScreen() = default;
    virtual bool fullscreen() const { return false; }
    // A request: the browser may refuse, and answers later.
    virtual void setFullscreen(bool) {}
};

// This build's page. Lives as long as the program.
PageScreen& pageScreen();

// This build's rules.
Rules rules();

// Whether the player can close the game from inside it. A web page cannot close itself.
bool canQuit();

// Whether opening audio is safe. A browser can refuse to create its audio context by throwing,
// which SDL does not catch and which would stop the game from starting.
bool audioUsable();

// Where this build's saves are kept. Lives as long as the program.
SaveStorage& saveStorage();

// This build's accounts; unavailable on the desktop, and in a browser build without
// PP_ACCOUNTS. Lives as long as the program.
account::AccountService& accountService();

// Creates the game and runs its frames; main() returns the result. On the desktop this returns
// when the player quits. In the browser it returns at once and the frames carry on afterwards.
int runGame();

} // namespace pp::platform
