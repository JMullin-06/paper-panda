#include "core/Game.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace pp {

namespace {
float moveToward(float v, float target, float maxDelta) {
  if (v < target) return std::min(v + maxDelta, target);
  return std::max(v - maxDelta, target);
}

constexpr Animation kIdle{0, 1, 1.f, true};
constexpr Animation kWalk{0, 4, 8.f, true};
constexpr Animation kSprint{0, 4, 14.f, true};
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
  pandaSheet_ = renderer_->createPlaceholderSheet(4, 32, 32, SDL_Color{200, 80, 40, 255});

  camera_.setBounds(kWorldW, kWorldH);
  camera_.snapTo(px_ + 16.f, py_ + 16.f);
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
    render();
  }
}

void Game::handleEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_EVENT_QUIT) running_ = false;
    input_.processEvent(e);
  }
}

void Game::update(float dt) {
  // Temporary: Pause quits until the pause menu exists.
  if (input_.pressed(Action::Pause)) running_ = false;

  // Free movement (no gravity yet) to exercise input, animation and camera.
  const bool sprint = input_.down(Action::Sprint);
  const float maxSpeed = sprint ? 220.f : 120.f;
  const float accel = 1200.f;
  vx_ = moveToward(vx_, input_.axisX() * maxSpeed, accel * dt);
  vy_ = moveToward(vy_, input_.axisY() * maxSpeed, accel * dt);
  px_ = std::clamp(px_ + vx_ * dt, 0.f, kWorldW - 32.f);
  py_ = std::clamp(py_ + vy_ * dt, 0.f, kWorldH - 32.f);

  if (vx_ < -1.f) facingLeft_ = true;
  if (vx_ > 1.f) facingLeft_ = false;

  const bool moving = std::fabs(vx_) > 5.f || std::fabs(vy_) > 5.f;
  animator_.play(!moving ? kIdle : (sprint ? kSprint : kWalk));
  animator_.update(dt);

  camera_.follow(px_ + 16.f, py_ + 16.f, dt);
}

void Game::render() {
  Renderer& r = *renderer_;
  r.beginFrame({235, 225, 200, 255});  // paper-ish background

  // Vertical stripes and a ground slab make scrolling visible.
  for (float x = 0.f; x < kWorldW; x += 128.f) {
    r.fillRect({x, 0.f, 4.f, kWorldH}, {215, 200, 170, 255}, camera_);
  }
  r.fillRect({0.f, kWorldH - 68.f, kWorldW, 68.f}, {120, 100, 80, 255}, camera_);

  r.drawSprite(pandaSheet_, animator_.frame(), px_, py_, facingLeft_, camera_);
  r.endFrame();
}

}  // namespace pp