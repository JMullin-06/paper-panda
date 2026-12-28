#include "platform/Platform.hpp"

#include "core/Game.hpp"

#include <emscripten.h>

#include <cstdio>
#include <exception>
#include <memory>

namespace pp::platform {
namespace {

// Outlives main(), which returns as soon as the frame callback is registered.
std::unique_ptr<Game> game;

// stderr is the browser console's error stream.
void fail(const char* what) { std::fprintf(stderr, "Fatal: %s\n", what); }

// One requestAnimationFrame callback.
void frame() {
    try {
        if (game->tick()) return;
        game->shutdown();
    } catch (const std::exception& e) {
        fail(e.what());
    }
    emscripten_cancel_main_loop();
    game.reset();
}

} // namespace

Rules rules() { return browserRules(); }

bool canQuit() { return false; }

int runGame() {
    try {
        game = std::make_unique<Game>();
    } catch (const std::exception& e) {
        fail(e.what());
        return 1;
    }
    // 0 fps: follow the display. false: return normally instead of unwinding the stack.
    emscripten_set_main_loop(frame, 0, false);
    return 0;
}

} // namespace pp::platform
