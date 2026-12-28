#include "platform/Platform.hpp"

#include "core/Game.hpp"

#include <cstdio>
#include <exception>

namespace pp::platform {

bool canQuit() { return true; }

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
