#include "platform/Platform.hpp"

#include "core/Game.hpp"

#include <emscripten.h>

#include <cstdio>
#include <exception>
#include <memory>

namespace pp::platform {
namespace {

// web/pre.js loads the saves before main() and does the syncing.
EM_JS(int, savesReadable, (), { return Module['ppSaves'].readable ? 1 : 0; });
EM_JS(void, commitSaves, (), { Module['ppSaves'].commit(); });
EM_JS(int, takeSaveFailure, (), { return Module['ppSaves'].takeFailure() ? 1 : 0; });

class BrowserStorage : public SaveStorage {
  public:
    bool readable() const override { return savesReadable() != 0; }
    void commit() override { commitSaves(); }
    bool takeFailure() override { return takeSaveFailure() != 0; }
};

// web/shell.js draws the page around the game. A custom page without it still runs.
EM_JS(int, pageIsFullscreen, (), {
    return Module['ppShell'] && Module['ppShell'].isFullscreen() ? 1 : 0;
});
EM_JS(void, pageSetFullscreen, (int on), {
    if (Module['ppShell']) Module['ppShell'].setFullscreen(!!on);
});
EM_JS(void, pageShowFatal, (const char* what), {
    if (Module['ppShell']) Module['ppShell'].fatal(UTF8ToString(what));
});

class BrowserScreen : public PageScreen {
  public:
    bool fullscreen() const override { return pageIsFullscreen() != 0; }
    void setFullscreen(bool on) override { pageSetFullscreen(on ? 1 : 0); }
};

// Closing a tab ends the program without warning. Being hidden is the last reliable notice.
EM_JS(void, installSaveFlush, (), {
    document.addEventListener('visibilitychange', function() {
        if (document.visibilityState === 'hidden') _ppFlushSaves();
    });
    window.addEventListener('pagehide', function() { _ppFlushSaves(); });
});

// Outlives main(), which returns as soon as the frame callback is registered.
std::unique_ptr<Game> game;

// stderr is the browser console's error stream. The page tells the player too.
void fail(const char* what) {
    std::fprintf(stderr, "Fatal: %s\n", what);
    pageShowFatal(what);
}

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

// Called from the page. No frames run in a hidden tab, so this can't wait for the next one.
extern "C" EMSCRIPTEN_KEEPALIVE void ppFlushSaves() {
    if (!game) return;
    try {
        game->flush();
    } catch (const std::exception& e) {
        fail(e.what());
    }
}

Rules rules() { return browserRules(); }

bool canQuit() { return false; }

bool audioUsable() { return canCreateAudioContext() != 0; }

SaveStorage& saveStorage() {
    static BrowserStorage storage;
    return storage;
}

PageScreen& pageScreen() {
    static BrowserScreen screen;
    return screen;
}

int runGame() {
    try {
        game = std::make_unique<Game>();
    } catch (const std::exception& e) {
        fail(e.what());
        return 1;
    }
    installAudioUnlock();
    installSaveFlush();
    // 0 fps: follow the display. false: return normally instead of unwinding the stack.
    emscripten_set_main_loop(frame, 0, false);
    return 0;
}

} // namespace pp::platform
