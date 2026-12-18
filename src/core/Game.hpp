#pragma once
#include "core/Camera.hpp"
#include "core/SdlDeleters.hpp"
#include "input/InputManager.hpp"
#include "render/Renderer.hpp"
#include "world/LevelSession.hpp"
#include "world/WorldDatabase.hpp"
#include <cstddef>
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
  enum class State { Playing, LevelComplete };

  void handleEvents();
  void update(float dt);                          // fixed step
  void updateCamera(float alpha, float frameDt);  // once per rendered frame
  void render(float alpha);
  void drawLevelCompletePanel(Renderer& r);

  void loadLevel(std::size_t worldIndex, int levelNumber);
  void advanceLevel();
  bool hasNextLevel() const;

  // Member order matters (destroyed in reverse): the session (bodies, level
  // textures) goes first, then textures, then the renderer, then the window.
  std::unique_ptr<SDL_Window, SdlDeleter> window_;
  std::unique_ptr<Renderer> renderer_;
  SpriteSheet pandaSheet_;
  WorldDatabase worlds_;
  std::unique_ptr<LevelSession> session_;

  InputManager input_;
  Camera camera_{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
  State state_ = State::Playing;
  std::size_t worldIndex_ = 0;
  int levelNumber_ = 1;
  bool running_ = true;
  bool debugOverlay_ = true;
};

}  // namespace pp