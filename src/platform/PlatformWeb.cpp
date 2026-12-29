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

// Browsers keep audio suspended until the player presses or clicks something, and some only
// let it resume from inside that event. SDL resumes from a timer, so also do it here. The
// listeners stay: audio can be suspended again later (a phone call, a sleeping computer).
// Module.SDL3.audioContext is SDL's own; check it still exists when updating SDL.
EM_JS(void, installAudioUnlock, (), {
    var unlock = function() {
        var context = Module['SDL3'] && Module['SDL3'].audioContext;
        if (context && context.state !== 'running' && context.state !== 'closed') {
            context.resume().catch(function() {}); // refused: the next press tries again
        }
    };
    // Capture phase, so nothing on the page can swallow the event first.
    ['keydown', 'pointerdown', 'pointerup', 'touchend'].forEach(function(type) {
        window.addEventListener(type, unlock, true);
    });
});

// Creating a context and closing it again is the only reliable way to know it will not throw.
EM_JS(int, canCreateAudioContext, (), {
    try {
        var context = new (window.AudioContext || window.webkitAudioContext)();
        context.close();
        return 1;
    } catch (error) {
        return 0;
    }
});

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

bool audioUsable() { return canCreateAudioContext() != 0; }

int runGame() {
    try {
        game = std::make_unique<Game>();
    } catch (const std::exception& e) {
        fail(e.what());
        return 1;
    }
    installAudioUnlock();
    // 0 fps: follow the display. false: return normally instead of unwinding the stack.
    emscripten_set_main_loop(frame, 0, false);
    return 0;
}

} // namespace pp::platform
