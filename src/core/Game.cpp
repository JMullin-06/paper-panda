#include "core/Game.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace pp {

namespace {
constexpr float kKillMargin = 96.f;  // fall this far below the level to respawn
constexpr const char* kPandaSheetPath = "assets/sprites/panda.png";
}  // namespace

Game::Game()
    : physics_(PhysicsWorld::kDefaultGravity),
      level_(physics_, testLevelRows()),
      player_(physics_, PlayerConfig{}, level_.spawnFeet()) {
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

  camera_.setBounds(level_.widthPx(), level_.heightPx());
  const SDL_FPoint c = player_.renderCenter(0.f);
  camera_.snapTo(c.x, c.y);
}

Game::~Game() {
  pandaSheet_ = SpriteSheet{};  // free textures while the renderer is alive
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
    const double frame = std::min(double(now - last) / double(freq), 0.25);
    last = now;
    accumulator += frame;

    handleEvents();
    while (accumulator >= kDt) {
      update(static_cast<float>(kDt));
      input_.endTick();  // edges are consumed per update step, not per frame
      accumulator -= kDt;
    }

    const float alpha = static_cast<float>(accumulator / kDt);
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
        player_.abilities().doubleJump = !player_.abilities().doubleJump;
      }
    }
  }
}

void Game::update(float dt) {
  // Temporary: Pause quits until the pause menu exists.
  if (input_.pressed(Action::Pause)) running_ = false;

  player_.update(input_, dt);
  physics_.step(dt);
  player_.postStep();

  // Kill plane: falling into the pit respawns at the level's spawn point.
  if (player_.feet().y > level_.heightPx() + kKillMargin) {
    player_.teleportToFeet(level_.spawnFeet());
    const SDL_FPoint c = player_.renderCenter(0.f);
    camera_.snapTo(c.x, c.y);
  }
}

void Game::updateCamera(float alpha, float frameDt) {
  const SDL_FPoint c = player_.renderCenter(alpha);
  camera_.follow(c.x, c.y, frameDt);
}

void Game::render(float alpha) {
  Renderer& r = *renderer_;
  r.beginFrame({235, 225, 200, 255});  // paper-ish background

  level_.render(r, camera_);
  const SDL_FPoint sp = player_.spritePosition(alpha);
  r.drawSprite(pandaSheet_, player_.frame(), sp.x, sp.y, player_.facingLeft(), camera_);

  if (debugOverlay_) {
    char line[96];
    const SDL_FPoint v = player_.velocity();
    std::snprintf(line, sizeof line, "grounded:%d vx:%4.0f vy:%5.0f airJumps:%d", player_.grounded(),
                  v.x, v.y, player_.airJumpsUsed());
    r.drawDebugText(6.f, 6.f, line);
    std::snprintf(line, sizeof line, "F1 overlay  F2 double jump: %s",
                  player_.abilities().doubleJump ? "ON" : "OFF");
    r.drawDebugText(6.f, 18.f, line);
  }
  r.endFrame();
}

}  // namespace pp