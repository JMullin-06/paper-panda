#include "core/Game.hpp"
#include <algorithm>
#include <string>

namespace pp {

Game::Game() {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
  }
  window_.reset(SDL_CreateWindow("Paper Panda", 1280, 720, SDL_WINDOW_RESIZABLE));
  if (!window_) {
    throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
  }
  renderer_.reset(SDL_CreateRenderer(window_.get(), nullptr));
  if (!renderer_) {
    throw std::runtime_error(std::string("SDL_CreateRenderer failed: ") + SDL_GetError());
  }
  SDL_SetRenderVSync(renderer_.get(), 1);
  SDL_SetRenderLogicalPresentation(renderer_.get(), kLogicalW, kLogicalH,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

Game::~Game() {
  // Destroy renderer/window before SDL_Quit.
  renderer_.reset();
  window_.reset();
  SDL_Quit();
}

void Game::run() {
  const Uint64 freq = SDL_GetPerformanceFrequency();
  Uint64 last = SDL_GetPerformanceCounter();
  double accumulator = 0.0;

  while (running_) {
    const Uint64 now = SDL_GetPerformanceCounter();
    // Clamp to avoid the "spiral of death" after a long stall (e.g. window drag).
    double frame = std::min(double(now - last) / double(freq), 0.25);
    last = now;
    accumulator += frame;

    handleEvents();
    while (accumulator >= kDt) {
      update(kDt);
      accumulator -= kDt;
    }
    render();
  }
}

void Game::handleEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_EVENT_QUIT) running_ = false;
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) running_ = false;
  }
}

void Game::update(double dt) {
  // Placeholder to prove the fixed-step loop works.
  testX_ += static_cast<float>(120.0 * dt);
  if (testX_ > kLogicalW) testX_ = -32.f;
}

void Game::render() {
  SDL_Renderer* r = renderer_.get();
  SDL_SetRenderDrawColor(r, 235, 225, 200, 255);  // paper-ish background
  SDL_RenderClear(r);
  SDL_SetRenderDrawColor(r, 200, 70, 50, 255);    // red-panda-ish placeholder
  SDL_FRect box{testX_, 160.f, 32.f, 32.f};
  SDL_RenderFillRect(r, &box);
  SDL_RenderPresent(r);
}

}  // namespace pp