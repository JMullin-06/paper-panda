#include "core/Game.hpp"

#include <cstdio>
#include <exception>

int main() {
    try {
        pp::Game game;
        game.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal: %s\n", e.what());
        return 1;
    }
    return 0;
}