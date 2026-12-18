#pragma once
#include <SDL3/SDL.h>
#include <memory>
#include <stdexcept>

namespace pp {

struct SdlDeleter {
  void operator()(SDL_Window* w) const { SDL_DestroyWindow(w); }
  void operator()(SDL_Renderer* r) const { SDL_DestroyRenderer(r); }
};

class Game {
public:
  static constexpr int kLogicalW = 640;
  static constexpr int kLogicalH = 360;
  static constexpr double kDt = 1.0 / 60.0;  // fixed update step (seconds)

  Game();
  ~Game();
  Game(const Game&) = delete;
  Game& operator=(const Game&) = delete;

  void run();

private:
  void handleEvents();
  void update(double dt);
  void render();

  std::unique_ptr<SDL_Window, SdlDeleter> window_;
  std::unique_ptr<SDL_Renderer, SdlDeleter> renderer_;
  bool running_ = true;
  float testX_ = 0.f;  // placeholder moving box, removed in Stage 3
};

}  // namespace pp