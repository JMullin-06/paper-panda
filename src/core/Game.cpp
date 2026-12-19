
#include "core/Game.hpp"
#include "ui/Hud.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace pp {

namespace {
constexpr const char* kPandaSheetPath = "assets/sprites/panda.png";
constexpr const char* kWorldsPath = "assets/data/worlds.json";
constexpr const char* kAnimationsPath = "assets/data/panda_animations.json";
constexpr const char* kWeaponsPath = "assets/data/weapons.json";
constexpr const char* kEnemiesPath = "assets/data/enemies.json";

constexpr float kIntroRiseTime = 0.6f;    // icon floats up over the panda
constexpr float kIntroPanelDelay = 0.6f;  // the tutorial panel appears after the icon rises
constexpr float kShakeDuration = 0.12f;
constexpr float kRespawnDelay = 0.8f;     // death screen shows its prompt after this
constexpr float kDeathFadeTime = 0.6f;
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

  playerData_.animations = AnimationSet::load(kAnimationsPath);
  playerData_.sword = SwordConfig::load(kWeaponsPath);
  playerData_.boomerang = BoomerangConfig::load(kWeaponsPath);
  enemies_ = EnemyDatabase::load(kEnemiesPath);

  // Use real art if present, otherwise a procedural placeholder. Either way the
  // sheet must contain every frame the animation data refers to.
  const AnimationSet& anims = playerData_.animations;
  const int framesNeeded = anims.requiredFrames();
  if (std::filesystem::exists(kPandaSheetPath)) {
    pandaSheet_ = renderer_->loadSpriteSheet(kPandaSheetPath, anims.frameWidth(), anims.frameHeight());
    if (pandaSheet_.columns() < framesNeeded) {
      throw std::runtime_error(std::string(kPandaSheetPath) + " has " +
                               std::to_string(pandaSheet_.columns()) + " frames but " +
                               kAnimationsPath + " needs " + std::to_string(framesNeeded));
    }
  } else {
    pandaSheet_ = renderer_->createPlaceholderSheet(framesNeeded, anims.frameWidth(),
                                                    anims.frameHeight(), SDL_Color{200, 80, 40, 255});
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
  auto next = std::make_unique<LevelSession>(*renderer_, world.levelPath(levelNumber), playerData_,
                                             enemies_, abilities);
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
      Player& p = session_->player();
      if (e.key.scancode == SDL_SCANCODE_F1) debugOverlay_ = !debugOverlay_;
      if (e.key.scancode == SDL_SCANCODE_F2) p.abilities().doubleJump = !p.abilities().doubleJump;
      if (e.key.scancode == SDL_SCANCODE_F3) p.abilities().sword = !p.abilities().sword;
      if (e.key.scancode == SDL_SCANCODE_F4) debugBoxes_ = !debugBoxes_;
      if (e.key.scancode == SDL_SCANCODE_F5) p.restoreHealth();
      if (e.key.scancode == SDL_SCANCODE_F6) p.abilities().boomerang = !p.abilities().boomerang;
    }
  }
}

void Game::update(float dt) {
  // Temporary: Pause quits until the pause menu exists.
  if (input_.pressed(Action::Pause)) running_ = false;
  toastTime_ = std::max(0.f, toastTime_ - dt);

  switch (state_) {
    case State::LevelComplete:
      session_->updateEffects(dt);
      if (input_.pressed(Action::Interact)) advanceLevel();
      return;
    case State::AbilityIntro:
      introTime_ += dt;
      session_->updateEffects(dt);
      if (introTime_ >= kIntroPanelDelay && input_.pressed(Action::Interact)) {
        state_ = State::Playing;
      }
      return;
    case State::Dead:
      deadTime_ += dt;
      session_->updateEffects(dt);
      if (deadTime_ >= kRespawnDelay && input_.pressed(Action::Interact)) {
        session_->respawnPlayer();
        const SDL_FPoint c = session_->player().renderCenter(0.f);
        camera_.snapTo(c.x, c.y);
        state_ = State::Playing;
      }
      return;
    case State::Playing:
      break;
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
    case LevelSession::Event::AbilityUnlocked:
      if (session_->lastUnlocked()) {
        state_ = State::AbilityIntro;
        introTime_ = 0.f;
      }
      break;
    case LevelSession::Event::CheckpointReached:
      toastTime_ = 2.0f;
      break;
    case LevelSession::Event::PlayerDied:
      state_ = State::Dead;
      deadTime_ = 0.f;
      break;
    case LevelSession::Event::None:
      break;
  }

  const float shake = session_->consumeShake();
  if (shake > 0.f) camera_.shake(shake, kShakeDuration);
}

void Game::updateCamera(float alpha, float frameDt) {
  const SDL_FPoint c = session_->player().renderCenter(alpha);
  camera_.follow(c.x, c.y, frameDt);
  camera_.updateShake(frameDt);
}

void Game::drawPanel(Renderer& r, const std::vector<std::string>& lines) {
  // A camera at (0,0) makes world-space draw calls behave as screen space.
  const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
  constexpr float kLineH = 12.f;

  std::size_t longest = 0;
  for (const std::string& l : lines) longest = std::max(longest, l.size());

  const float w = static_cast<float>(longest * 8) + 32.f;
  const float h = static_cast<float>(lines.size()) * kLineH + 24.f;
  const float x = (static_cast<float>(kLogicalW) - w) * 0.5f;
  const float y = (static_cast<float>(kLogicalH) - h) * 0.5f;
  r.fillRect({x - 2.f, y - 2.f, w + 4.f, h + 4.f}, {60, 45, 35, 255}, screen);
  r.fillRect({x, y, w, h}, {245, 235, 210, 255}, screen);

  for (std::size_t i = 0; i < lines.size(); ++i) {
    if (lines[i].empty()) continue;
    const float tx = x + (w - static_cast<float>(lines[i].size() * 8)) * 0.5f;
    r.drawDebugText(tx, y + 12.f + static_cast<float>(i) * kLineH, lines[i]);
  }
}

void Game::drawAbilityIntro(Renderer& r, float alpha) {
  const AbilityInfo* info = session_->lastUnlocked();
  if (!info) return;

  // The icon floats up above the panda's head (world space, so it follows the camera).
  const SDL_FPoint c = session_->player().renderCenter(alpha);
  const float rise = std::min(introTime_ / kIntroRiseTime, 1.f);
  drawAbilityIcon(r, camera_, info->id, {c.x, c.y - 30.f - rise * 22.f}, introTime_);

  if (introTime_ < kIntroPanelDelay) return;
  std::vector<std::string> lines;
  lines.push_back(std::string(info->name) + " ACQUIRED!");
  lines.emplace_back();
  for (const std::string_view line : info->tutorial) lines.emplace_back(line);
  lines.emplace_back();
  lines.emplace_back("Press E to continue");
  drawPanel(r, lines);
}

void Game::drawDeathScreen(Renderer& r) {
  const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
  const float fade = std::min(deadTime_ / kDeathFadeTime, 1.f);
  r.fillRect({0.f, 0.f, static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)},
             {25, 10, 10, static_cast<Uint8>(fade * 150.f)}, screen);
  if (deadTime_ >= kRespawnDelay) {
    drawPanel(r, {"YOU DIED", "", "Press E to respawn"});
  }
}

void Game::render(float alpha) {
  Renderer& r = *renderer_;
  r.beginFrame({235, 225, 200, 255});  // paper-ish background

  session_->render(r, camera_, pandaSheet_, alpha, debugBoxes_);

  const Player& player = session_->player();
  drawHud(r, player, kLogicalW, kLogicalH);

  if (toastTime_ > 0.f) {
    const std::string msg = "CHECKPOINT REACHED";
    r.drawDebugText((static_cast<float>(kLogicalW) - static_cast<float>(msg.size() * 8)) * 0.5f, 14.f,
                    msg);
  }

  if (debugOverlay_) {
    constexpr float kTop = 52.f;  // below the HUD
    char line[160];
    const SDL_FPoint v = player.velocity();
    std::snprintf(line, sizeof line, "hp:%d/%d inv:%d grounded:%d vx:%4.0f vy:%5.0f", player.health(),
                  player.maxHealth(), player.invulnerable(), player.grounded(), v.x, v.y);
    r.drawDebugText(6.f, kTop, line);
    std::snprintf(line, sizeof line, "dbl:%s sword:%s boom:%s%s swing:%d",
                  player.abilities().doubleJump ? "ON" : "OFF",
                  player.abilities().sword ? "ON" : "OFF",
                  player.abilities().boomerang ? "ON" : "OFF",
                  player.boomerangInFlight() ? "(flying)" : "", player.attackStep());
    r.drawDebugText(6.f, kTop + 12.f, line);
    r.drawDebugText(6.f, kTop + 24.f, "F1 overlay F2 dbl F3 sword F4 boxes F5 heal F6 boom");
    std::snprintf(line, sizeof line, "%s  L%02d", worlds_.worlds()[worldIndex_].name.c_str(),
                  levelNumber_);
    r.drawDebugText(6.f, kTop + 36.f, line);
  }

  if (state_ == State::AbilityIntro) drawAbilityIntro(r, alpha);
  if (state_ == State::Dead) drawDeathScreen(r);
  if (state_ == State::LevelComplete) {
    drawPanel(r, {"LEVEL COMPLETE", "",
                  hasNextLevel() ? "Press E for the next level"
                                 : "No more levels yet. Press E to replay the world"});
  }
  r.endFrame();
}

}  // namespace pp
