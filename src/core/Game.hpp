#pragma once
#include "core/Camera.hpp"
#include "core/SdlDeleters.hpp"
#include "gameplay/Player.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Renderer.hpp"
#include "world/Level.hpp"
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
  void update(float dt);                          // fixed step
  void updateCamera(float alpha, float frameDt);  // once per rendered frame
  void render(float alpha);

  // Member order matters (destroyed in reverse): the player's body, then the
  // level's bodies, then the physics world; textures before renderer before window.
  std::unique_ptr<SDL_Window, SdlDeleter> window_;
  std::unique_ptr<Renderer> renderer_;
  SpriteSheet pandaSheet_;
  PhysicsWorld physics_;
  Level level_;
  Player player_;

  InputManager input_;
  Camera camera_{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
  bool running_ = true;
  bool debugOverlay_ = true;
};

}  // namespace pp