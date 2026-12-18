#pragma once
#include "core/Camera.hpp"
#include "core/SdlDeleters.hpp"
#include "input/InputManager.hpp"
#include "render/Animator.hpp"
#include "render/Renderer.hpp"
#include <memory>

namespace pp {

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
  void update(float dt);
  void render();

  // Member order matters: members are destroyed in reverse order, so the
  // sprite sheet (textures) goes before the renderer, which goes before the window.
  std::unique_ptr<SDL_Window, SdlDeleter> window_;
  std::unique_ptr<Renderer> renderer_;
  SpriteSheet pandaSheet_;

  InputManager input_;
  Camera camera_{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
  Animator animator_;
  bool running_ = true;

  // Temporary demo state, replaced by the real Player in Stage 4.
  static constexpr float kWorldW = 1600.f;
  static constexpr float kWorldH = 720.f;
  float px_ = 100.f, py_ = 560.f;
  float vx_ = 0.f, vy_ = 0.f;
  bool facingLeft_ = false;
};

}  // namespace pp