#include "core/Game.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace pp {

namespace {
constexpr const char* kPandaSheetPath = "assets/sprites/panda.png";
constexpr const char* kWorldsPath = "assets/data/worlds.json";
}  // namespace

Game::Game() {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
  }
  window_.reset(SDL_CreateWindow("Paper Panda", 1280, 720, SDL_WINDOW_RESIZABLE));
  if (!window_) {
    throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
  }
  renderer_ = std::make_unique<Renderer>(window_.get(), kLogicalW, kLogicalH);

  // Use real art if present (4+ frames of 32x32 in a horizontal strip),
  // otherwise fall back to the procedural placeholder.
  if (std::filesystem::exists(kPandaSheetPath)) {
    pandaSheet_ = renderer_->loadSpriteSheet(kPandaSheetPath, 32, 32);
  } else {
    pandaSheet_ = renderer_->createPlaceholderSheet(4, 32, 32, SDL_Color{200, 80, 40, 255});
  }

  worlds_ = WorldDatabase::load(kWorldsPath);
  loadLevel(0, 1);
}

Game::~Game() {
  session_.reset();             // level textures + physics bodies first
  pandaSheet_ = SpriteSheet{};  // then our textures, while the renderer is alive
  renderer_.reset();
  window_.reset();
  SDL_Quit();
}

void Game::loadLevel(std::size_t worldIndex, int levelNumber) {
  const WorldDef& world = worlds_.worlds().at(worldIndex);

  // Abilities are permanent: carry them over from the previous level.
  const Abilities abilities = session_ ? session_->player().abilities() : Abilities{};

  // Build the new session first so a bad map leaves the current level intact.
  auto next = std::make_unique<LevelSession>(*renderer_, world.levelPath(levelNumber),
                                             PlayerConfig{}, abilities);
  session_ = std::move(next);
  worldIndex_ = worldIndex;
  levelNumber_ = levelNumber;
  state_ = State::Playing;

  camera_.setBounds(session_->level().widthPx(), session_->level().heightPx());
  const SDL_FPoint c = session_->player().renderCenter(0.f);
  camera_.snapTo(c.x, c.y);

  const std::string title = "Paper Panda - " + world.name + " - Level " + std::to_string(levelNumber);
  SDL_SetWindowTitle(window_.get(), title.c_str());
}

bool Game::hasNextLevel() const {
  const WorldDef& world = worlds_.worlds()[worldIndex_];
  const int next = levelNumber_ + 1;
  return next <= world.levelCount && std::filesystem::exists(world.levelPath(next));
}

void Game::advanceLevel() {
  // Placeholder until world/level select (Stage 14): wrap to level 1 after the last one.
  loadLevel(worldIndex_, hasNextLevel() ? levelNumber_ + 1 : 1);
}

void Game::run() {
  const Uint64 freq = SDL_GetPerformanceFrequency();
  Uint64 last = SDL_GetPerformanceCounter();
  double accumulator = 0.0;

  while (running_) {
    const Uint64 now = SDL_GetPerformanceCounter();
    // Clamp to avoid the "spiral of death" after a long stall (e.g. window drag).
    const double frame = std::min(double(now - last) / double(freq), 0.25);
    last = now;
    accumulator += frame;

    handleEvents();
    while (accumulator >= kDt) {
      update(static_cast<float>(kDt));
      input_.endTick();  // edges are consumed per update step, not per frame
      accumulator -= kDt;
    }

    // When gameplay is frozen, stop interpolating so the sprite doesn't wobble.
    float alpha = static_cast<float>(accumulator / kDt);
    if (state_ != State::Playing) alpha = 1.f;
    updateCamera(alpha, static_cast<float>(frame));
    render(alpha);
  }
}

void Game::handleEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_EVENT_QUIT) running_ = false;
    input_.processEvent(e);

    // Temporary developer shortcuts (raw keys on purpose; not rebindable).
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
      if (e.key.scancode == SDL_SCANCODE_F1) debugOverlay_ = !debugOverlay_;
      if (e.key.scancode == SDL_SCANCODE_F2) {
        Abilities& a = session_->player().abilities();
        a.doubleJump = !a.doubleJump;
      }
    }
  }
}

void Game::update(float dt) {
  // Temporary: Pause quits until the pause menu exists.
  if (input_.pressed(Action::Pause)) running_ = false;

  if (state_ == State::LevelComplete) {
    if (input_.pressed(Action::Interact)) advanceLevel();
    return;
  }

  switch (session_->update(input_, dt)) {
    case LevelSession::Event::Respawned: {
      const SDL_FPoint c = session_->player().renderCenter(0.f);
      camera_.snapTo(c.x, c.y);
      break;
    }
    case LevelSession::Event::ReachedExit:
      state_ = State::LevelComplete;
      break;
    case LevelSession::Event::None:
      break;
  }
}

void Game::updateCamera(float alpha, float frameDt) {
  const SDL_FPoint c = session_->player().renderCenter(alpha);
  camera_.follow(c.x, c.y, frameDt);
}

void Game::drawLevelCompletePanel(Renderer& r) {
  // A camera at (0,0) makes world-space draw calls behave as screen space.
  const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
  const std::string title = "LEVEL COMPLETE";
  const std::string hint =
      hasNextLevel() ? "Press E for the next level" : "No more levels yet. Press E to replay the world";

  const float w = static_cast<float>(std::max(title.size(), hint.size()) * 8 + 32);
  const float h = 64.f;
  const float x = (static_cast<float>(kLogicalW) - w) * 0.5f;
  const float y = (static_cast<float>(kLogicalH) - h) * 0.5f;
  r.fillRect({x - 2.f, y - 2.f, w + 4.f, h + 4.f}, {60, 45, 35, 255}, screen);
  r.fillRect({x, y, w, h}, {245, 235, 210, 255}, screen);
  r.drawDebugText(x + (w - static_cast<float>(title.size() * 8)) * 0.5f, y + 16.f, title);
  r.drawDebugText(x + (w - static_cast<float>(hint.size() * 8)) * 0.5f, y + 38.f, hint);
}

void Game::render(float alpha) {
  Renderer& r = *renderer_;
  r.beginFrame({235, 225, 200, 255});  // paper-ish background

  session_->level().render(r, camera_);
  const Player& player = session_->player();
  const SDL_FPoint sp = player.spritePosition(alpha);
  r.drawSprite(pandaSheet_, player.frame(), sp.x, sp.y, player.facingLeft(), camera_);

  if (debugOverlay_) {
    char line[128];
    const SDL_FPoint v = player.velocity();
    std::snprintf(line, sizeof line, "grounded:%d vx:%4.0f vy:%5.0f airJumps:%d", player.grounded(),
                  v.x, v.y, player.airJumpsUsed());
    r.drawDebugText(6.f, 6.f, line);
    std::snprintf(line, sizeof line, "F1 overlay  F2 double jump: %s",
                  player.abilities().doubleJump ? "ON" : "OFF");
    r.drawDebugText(6.f, 18.f, line);
    std::snprintf(line, sizeof line, "%s  L%02d", worlds_.worlds()[worldIndex_].name.c_str(),
                  levelNumber_);
    r.drawDebugText(6.f, 30.f, line);
  }

  if (state_ == State::LevelComplete) drawLevelCompletePanel(r);
  r.endFrame();
}

}  // namespace pp