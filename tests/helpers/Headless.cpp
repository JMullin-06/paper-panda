#include "Headless.hpp"

#include <stdexcept>
#include <string>

namespace pp::test {

SDL_Window* HeadlessTest::window_ = nullptr;
Renderer* HeadlessTest::renderer_ = nullptr;

void HeadlessTest::SetUpTestSuite() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
    window_ = SDL_CreateWindow("pp-test", 640, 360, SDL_WINDOW_HIDDEN);
    if (!window_)
        throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
    renderer_ = new Renderer(window_, 640, 360);
}

void HeadlessTest::TearDownTestSuite() {
    delete renderer_;  // before the window it was created from
    renderer_ = nullptr;
    if (window_) SDL_DestroyWindow(window_);
    window_ = nullptr;
    SDL_Quit();
}

} // namespace pp::test
