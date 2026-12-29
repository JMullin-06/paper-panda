#include "platform/Platform.hpp"

#include "core/Game.hpp"

#include <cstdio>
#include <exception>

namespace pp::platform {

Rules rules() { return desktopRules(); }

bool canQuit() { return true; }

bool audioUsable() { return true; } // SDL reports its own failures

SaveStorage& saveStorage() {
    static SaveStorage files; // a written file is already permanent
    return files;
}

int runGame() {
    try {
        Game game;
        game.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal: %s\n", e.what());
        return 1;
    }
    return 0;
}

} // namespace pp::platform
