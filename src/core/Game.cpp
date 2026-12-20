#include "core/Game.hpp"
#include "ui/Hud.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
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
constexpr const char* kBossesPath = "assets/data/bosses.json";
constexpr const char* kSoundsPath = "assets/data/sounds.json";

constexpr float kIntroRiseTime = 0.6f;    // icon floats up over the panda
constexpr float kIntroPanelDelay = 0.6f;  // the tutorial panel appears after the icon rises
constexpr float kShakeDuration = 0.12f;
constexpr float kRespawnDelay = 0.8f;     // death screen shows its prompt after this
constexpr float kDeathFadeTime = 0.6f;

std::string levelLabel(int n) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "Level %02d", n);
  return buf;
}

// Order must match the Action enum.
constexpr std::array<const char*, kActionCount> kActionLabels = {
    "Move left", "Move right", "Move up", "Move down", "Jump",
    "Sprint", "Sword attack", "Boomerang", "Interact", "Pause"};

constexpr std::array<std::pair<int, int>, 4> kWindowSizes = {
    {{960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}}};

// Rows of the settings menu (order matches enterMenu).
enum SettingsRow {
  kRowMaster, kRowMusic, kRowSfx, kRowFullscreen, kRowSize, kRowVsync, kRowScaling,
  kRowControls, kRowBack
};

std::string bindingName(const Binding& b) {
  if (b.device == Binding::Device::Mouse) {
    switch (b.code) {
      case 1: return "Left Click";
      case 2: return "Middle Click";
      case 3: return "Right Click";
      default: return "Mouse " + std::to_string(b.code);
    }
  }
  const char* n = SDL_GetScancodeName(static_cast<SDL_Scancode>(b.code));
  return (n && *n) ? n : "?";
}

std::string bindingList(const std::vector<Binding>& list) {
  std::string out;
  for (const Binding& b : list) {
    if (!out.empty()) out += ", ";
    out += bindingName(b);
  }
  return out.empty() ? "(none)" : out;
}

std::string percent(float v) {
  return "< " + std::to_string(static_cast<int>(std::lround(v * 100.f))) + "% >";
}

// How long the world freezes when a cue plays: a hit "lands" more when it has a pause.
float hitStopFor(Sfx s) {
  switch (s) {
    case Sfx::Hit: return 0.05f;
    case Sfx::Clink: return 0.04f;
    case Sfx::EnemyDie:
    case Sfx::WallBreak: return 0.09f;
    case Sfx::Hurt: return 0.08f;
    case Sfx::Death: return 0.15f;
    default: return 0.f;
  }
}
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
  audio_.init(kSoundsPath);  // optional: failure just means no sound

  playerData_.animations = AnimationSet::load(kAnimationsPath);
  playerData_.sword = SwordConfig::load(kWeaponsPath);
  playerData_.boomerang = BoomerangConfig::load(kWeaponsPath);
  enemies_ = EnemyDatabase::load(kEnemiesPath);
  bosses_ = BossDatabase::load(kBossesPath);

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

  save_ = SaveFile(SaveFile::defaultPath());
  std::fprintf(stderr, "Save file: %s\n", save_.path().string().c_str());
  const SaveFile::LoadResult loaded = save_.load();
  if (loaded.status == SaveFile::LoadStatus::Loaded ||
      loaded.status == SaveFile::LoadStatus::Recovered) {
    progress_ = loaded.data.progress;
    settings_ = loaded.data.settings;
    for (std::size_t i = 0; i < kActionCount; ++i) {
      if (!loaded.data.bindings[i].empty()) {
        input_.setBindings(static_cast<Action>(i), loaded.data.bindings[i]);
      }
    }
  }
  if (!loaded.message.empty()) {
    menuMessage_ = loaded.message;
    messageTime_ = 8.f;
  }
  applySettings();
  enterMenu(State::MainMenu);
}

Game::~Game() {
  audio_.shutdown();  // the audio stream must close before SDL_Quit
  session_.reset();             // level textures + physics bodies first
  pandaSheet_ = SpriteSheet{};  // then our textures, while the renderer is alive
  renderer_.reset();
  window_.reset();
  SDL_Quit();
}

void Game::applySettings() {
  settings_.sanitize();
  SDL_SetWindowFullscreen(window_.get(), settings_.fullscreen);
  if (!settings_.fullscreen) {
    SDL_SetWindowSize(window_.get(), settings_.windowWidth, settings_.windowHeight);
  }
  renderer_->setVSync(settings_.vsync);
  renderer_->setIntegerScaling(settings_.integerScaling);
  applyAudioSettings();
}

void Game::applyAudioSettings() {
  audio_.setVolumes(settings_.masterVolume, settings_.musicVolume, settings_.sfxVolume);
}

void Game::updateAudio() {
  // Music follows the context: menu, then the world's track, then the boss track.
  std::string track = "menu";
  if (session_) {
    track = worlds_.worlds()[worldIndex_].id;
    if (session_->bossStatus()) track = "boss";  // empty once the boss is defeated
  }
  audio_.playMusic(track, track == "boss" ? 0.4f : 1.2f);

  // Quieter music whenever something overlays the game.
  const bool ducked = state_ == State::Paused || state_ == State::Dead ||
                      state_ == State::AbilityIntro || (session_ && isMenu(state_));
  if (ducked != musicDucked_) {
    musicDucked_ = ducked;
    audio_.setDucked(ducked);
  }
}

void Game::captureWindowSettings() {
  if (SDL_GetWindowFlags(window_.get()) & SDL_WINDOW_FULLSCREEN) return;  // keep the windowed size
  int w = 0, h = 0;
  if (SDL_GetWindowSize(window_.get(), &w, &h) && w > 0 && h > 0) {
    settings_.windowWidth = w;
    settings_.windowHeight = h;
  }
}

bool Game::saveGame() {
  captureWindowSettings();
  SaveData data;
  data.progress = progress_;
  data.settings = settings_;
  for (std::size_t i = 0; i < kActionCount; ++i) {
    data.bindings[i] = input_.bindings(static_cast<Action>(i));
  }
  try {
    save_.save(data);
    saveDirty_ = false;
    return true;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Could not save: %s\n", e.what());
    toastMessage_ = "COULD NOT SAVE (see console)";
    toastTime_ = 4.f;
    return false;
  }
}

void Game::continueGame() {
  const auto last = progress_.lastPlayed();
  const auto& worlds = worlds_.worlds();
  const auto it = last ? std::find_if(worlds.begin(), worlds.end(),
                                      [&](const WorldDef& w) { return w.id == last->first; })
                       : worlds.end();
  if (it == worlds.end()) {  // nothing sensible to resume: let the player choose
    enterMenu(State::WorldSelect, 0);
    return;
  }

  const std::size_t wi = static_cast<std::size_t>(it - worlds.begin());
  const WorldDef& w = *it;
  int n = last->second;
  // A finished level continues into the next one, if it exists and is open.
  if (progress_.levelComplete(w.id, n) && n < w.levelCount &&
      std::filesystem::exists(w.levelPath(n + 1)) && progress_.levelUnlocked(w, n + 1)) {
    ++n;
  }
  if (std::filesystem::exists(w.levelPath(n)) && progress_.levelUnlocked(w, n)) {
    startLevel(wi, n);  // on failure it sets a message and we stay on the menu
    return;
  }
  worldIndex_ = wi;
  enterMenu(State::LevelSelect, firstOpenLevel(wi));
}

// ---------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------

void Game::adjustSetting(int row, int dir, bool confirm) {
  bool changed = false;
  auto stepVolume = [&](float& v) {
    if (dir == 0) return;
    v = std::clamp(std::round((v + static_cast<float>(dir) * 0.1f) * 10.f) / 10.f, 0.f, 1.f);
    changed = true;
  };
  const bool flip = dir != 0 || confirm;

  switch (row) {
    case kRowMaster: stepVolume(settings_.masterVolume); break;
    case kRowMusic: stepVolume(settings_.musicVolume); break;
    case kRowSfx: stepVolume(settings_.sfxVolume); break;
    case kRowFullscreen:
      if (flip) {
        captureWindowSettings();  // remember the windowed size first
        settings_.fullscreen = !settings_.fullscreen;
        applySettings();
        changed = true;
      }
      break;
    case kRowSize:
      if (dir != 0 && !settings_.fullscreen) {
        // Find the nearest preset to the current width, then step from there.
        std::size_t best = 0;
        int bestDiff = INT_MAX;
        for (std::size_t i = 0; i < kWindowSizes.size(); ++i) {
          const int diff = std::abs(kWindowSizes[i].first - settings_.windowWidth);
          if (diff < bestDiff) {
            bestDiff = diff;
            best = i;
          }
        }
        const int next = std::clamp(static_cast<int>(best) + dir, 0, static_cast<int>(kWindowSizes.size()) - 1);
        settings_.windowWidth = kWindowSizes[static_cast<std::size_t>(next)].first;
        settings_.windowHeight = kWindowSizes[static_cast<std::size_t>(next)].second;
        applySettings();
        changed = true;
      }
      break;
    case kRowVsync:
      if (flip) {
        settings_.vsync = !settings_.vsync;
        applySettings();
        changed = true;
      }
      break;
    case kRowScaling:
      if (flip) {
        settings_.integerScaling = !settings_.integerScaling;
        applySettings();
        changed = true;
      }
      break;
    case kRowControls:
      if (confirm) {
        enterMenu(State::Controls, 0);
        return;
      }
      break;
    case kRowBack:
      if (confirm) {
        leaveSettings();
        return;
      }
      break;
    default:
      break;
  }

  if (changed) {
    saveDirty_ = true;
    if (row <= kRowSfx) applyAudioSettings();  // sliders take effect immediately
    audio_.play(Sfx::MenuMove);                // doubles as a volume preview
    enterMenu(State::Settings, row);  // rebuild the rows so the values refresh
  }
}

void Game::leaveSettings() {
  if (saveDirty_) saveGame();
  if (settingsReturn_ == State::Paused && session_) enterMenu(State::Paused, 2);
  else enterMenu(State::MainMenu, 2);
}

void Game::leaveControls() {
  capturing_ = false;
  if (saveDirty_) saveGame();
  enterMenu(State::Settings, kRowControls);
}

void Game::finishCapture(const Binding* binding) {
  audio_.play(Sfx::MenuSelect);
  capturing_ = false;
  if (binding) rebind(captureAction_, *binding);
  enterMenu(State::Controls, static_cast<int>(captureAction_));
}

void Game::rebind(Action action, const Binding& nb) {
  const std::vector<Binding> old = input_.bindings(action);
  const bool hadOld = !old.empty();

  // If another action already uses this input, that action takes over our old
  // primary binding (a swap), so nothing is ever left unbound.
  for (std::size_t i = 0; i < kActionCount; ++i) {
    const Action other = static_cast<Action>(i);
    if (other == action) continue;
    std::vector<Binding> list = input_.bindings(other);
    bool had = false;
    for (Binding& b : list) {
      if (b == nb) {
        had = true;
        if (hadOld) b = old.front();
      }
    }
    if (!had) continue;
    std::vector<Binding> unique;  // drop duplicates the swap may have created
    for (const Binding& b : list) {
      if (std::find(unique.begin(), unique.end(), b) == unique.end()) unique.push_back(b);
    }
    input_.setBindings(other, unique);
    menuMessage_ = std::string("Swapped with \"") + kActionLabels[i] + "\"";
    messageTime_ = 3.f;
  }

  input_.setBindings(action, {nb});
  saveDirty_ = true;
}

void Game::clearHitStop() {
  hitStop_ = 0.f;
  input_.setHoldEdges(false);
}

void Game::restartFromCheckpoint() {
  session_->respawnPlayer();
  camera_.setBoundsRect(session_->cameraBounds());
  const SDL_FPoint c = session_->player().renderCenter(0.f);
  camera_.snapTo(c.x, c.y);
  state_ = State::Playing;
}

int Game::firstOpenLevel(std::size_t worldIndex) const {
  const WorldDef& w = worlds_.worlds()[worldIndex];
  int firstEnabled = -1;
  for (int n = 1; n <= w.levelCount; ++n) {
    if (!progress_.levelUnlocked(w, n) || !std::filesystem::exists(w.levelPath(n))) continue;
    if (firstEnabled < 0) firstEnabled = n - 1;
    if (!progress_.levelComplete(w.id, n)) return n - 1;  // first unfinished level
  }
  return std::max(firstEnabled, 0);
}

void Game::enterMenu(State menuState, int selected) {
  if (!isMenu(menuState) && menuState != State::Paused) return;
  state_ = menuState;
  if (menuState != State::Paused) SDL_SetWindowTitle(window_.get(), "Paper Panda");

  std::vector<MenuItem> items;
  switch (menuState) {
    case State::MainMenu: {
      const bool canContinue = progress_.hasProgress();
      items.push_back({"Continue", canContinue ? "" : "NO SAVE", canContinue});
      items.push_back({"New Game", "", true});
      items.push_back({"Settings", "", true});
      items.push_back({"Quit", "", true});
      break;
    }
    case State::Paused:
      items.push_back({"Resume", "", true});
      items.push_back({"Restart from checkpoint", "", true});
      items.push_back({"Settings", "", true});
      items.push_back({"Quit to level select", "", true});
      break;
    case State::Settings: {
      const std::string size = std::to_string(settings_.windowWidth) + "x" + std::to_string(settings_.windowHeight);
      items.push_back({"Master volume", percent(settings_.masterVolume), true});
      items.push_back({"Music volume", percent(settings_.musicVolume), true});
      items.push_back({"SFX volume", percent(settings_.sfxVolume), true});
      items.push_back({"Fullscreen", settings_.fullscreen ? "< ON >" : "< OFF >", true});
      items.push_back({"Window size", "< " + size + " >", !settings_.fullscreen});
      items.push_back({"VSync", settings_.vsync ? "< ON >" : "< OFF >", true});
      items.push_back({"Pixel scaling", settings_.integerScaling ? "< INTEGER >" : "< FIT >", true});
      items.push_back({"Controls", "", true});
      items.push_back({"Back", "", true});
      break;
    }
    case State::Controls:
      for (std::size_t i = 0; i < kActionCount; ++i) {
        const Action a = static_cast<Action>(i);
        const bool waiting = capturing_ && a == captureAction_;
        items.push_back({kActionLabels[i], waiting ? "press a key..." : bindingList(input_.bindings(a)), true});
      }
      items.push_back({"Reset to defaults", "", true});
      items.push_back({"Back", "", true});
      break;
    case State::ConfirmNew:
      items.push_back({"Cancel", "", true});
      items.push_back({"Erase progress and start over", "", true});
      break;

    case State::WorldSelect:
      for (std::size_t i = 0; i < worlds_.worlds().size(); ++i) {
        const WorldDef& w = worlds_.worlds()[i];
        const bool unlocked = progress_.worldUnlocked(worlds_, i);
        const bool playable = std::filesystem::exists(w.levelPath(1));
        std::string status;
        if (!unlocked) status = "LOCKED";
        else if (!playable) status = "COMING SOON";
        else status = std::to_string(progress_.completedCount(w)) + "/" + std::to_string(w.levelCount);
        items.push_back({w.name, status, unlocked && playable});
      }
      break;

    case State::LevelSelect: {
      const WorldDef& w = worlds_.worlds()[worldIndex_];
      for (int n = 1; n <= w.levelCount; ++n) {
        const bool exists = std::filesystem::exists(w.levelPath(n));
        const bool unlocked = progress_.levelUnlocked(w, n);
        std::string status;
        if (progress_.levelComplete(w.id, n)) status = "DONE";
        else if (!exists) status = "COMING SOON";
        else if (!unlocked) status = "LOCKED";
        else status = "NEW";
        items.push_back({levelLabel(n), status, exists && unlocked});
      }
      break;
    }
    default:
      break;
  }
  menu_.setItems(std::move(items), selected);
}

void Game::updateMenu() {
  if (capturing_) return;  // handleEvents owns the keyboard while we wait for a key

  // Arrow keys, Enter and Esc always work, so rebinding can never lock you out of the menus.
  auto edge = [&](Action a, SDL_Scancode alt) { return input_.pressed(a) || input_.keyPressed(alt); };
  const int before = menu_.selected();
  if (edge(Action::MoveUp, SDL_SCANCODE_UP)) menu_.move(-1);
  if (edge(Action::MoveDown, SDL_SCANCODE_DOWN)) menu_.move(1);
  if (menu_.selected() != before) audio_.play(Sfx::MenuMove);
  const int dir = (edge(Action::MoveRight, SDL_SCANCODE_RIGHT) ? 1 : 0) -
                  (edge(Action::MoveLeft, SDL_SCANCODE_LEFT) ? 1 : 0);
  const bool confirm = input_.pressed(Action::Interact) || input_.pressed(Action::Jump) ||
                       input_.keyPressed(SDL_SCANCODE_RETURN) || input_.keyPressed(SDL_SCANCODE_KP_ENTER);
  const bool back = input_.pressed(Action::Pause) || input_.keyPressed(SDL_SCANCODE_ESCAPE);
  if (back) audio_.play(Sfx::MenuBack);
  else if (confirm && state_ != State::Settings) audio_.play(Sfx::MenuSelect);

  switch (state_) {
    case State::MainMenu:
      if (back) {
        running_ = false;
      } else if (confirm) {
        switch (menu_.selected()) {
          case 0: continueGame(); break;
          case 1:
            if (progress_.hasProgress()) enterMenu(State::ConfirmNew);
            else enterMenu(State::WorldSelect, 0);
            break;
          case 2:
            settingsReturn_ = State::MainMenu;
            enterMenu(State::Settings);
            break;
          default: running_ = false; break;
        }
      }
      break;

    case State::ConfirmNew:
      if (back || (confirm && menu_.selected() == 0)) {
        enterMenu(State::MainMenu, 1);
      } else if (confirm) {
        save_.archive("before-new-game");  // safety net: the old save is kept
        progress_ = ProgressState{};
        worldIndex_ = 0;
        saveGame();
        enterMenu(State::WorldSelect, 0);
      }
      break;

    case State::WorldSelect:
      if (back) {
        enterMenu(State::MainMenu);
      } else if (confirm) {
        worldIndex_ = static_cast<std::size_t>(menu_.selected());
        enterMenu(State::LevelSelect, firstOpenLevel(worldIndex_));
      }
      break;

    case State::LevelSelect:
      if (back) enterMenu(State::WorldSelect, static_cast<int>(worldIndex_));
      else if (confirm) startLevel(worldIndex_, menu_.selected() + 1);
      break;

    case State::Paused:
      if (back) {
        state_ = State::Playing;
      } else if (confirm) {
        switch (menu_.selected()) {
          case 0: state_ = State::Playing; break;
          case 1: restartFromCheckpoint(); break;
          case 2:
            settingsReturn_ = State::Paused;
            enterMenu(State::Settings);
            break;
          default: leaveLevel(); break;
        }
      }
      break;

    case State::Settings:
      if (back) leaveSettings();
      else if (dir != 0 || confirm) adjustSetting(menu_.selected(), dir, confirm);
      break;

    case State::Controls:
      if (back) {
        leaveControls();
      } else if (confirm) {
        const int row = menu_.selected();
        if (row < static_cast<int>(kActionCount)) {
          capturing_ = true;
          captureAction_ = static_cast<Action>(row);
          enterMenu(State::Controls, row);
        } else if (row == static_cast<int>(kActionCount)) {
          input_.resetToDefaults();
          saveDirty_ = true;
          enterMenu(State::Controls, row);
        } else {
          leaveControls();
        }
      }
      break;

    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Levels
// ---------------------------------------------------------------------------

void Game::loadLevel(std::size_t worldIndex, int levelNumber) {
  const WorldDef& world = worlds_.worlds().at(worldIndex);

  // Build the new session first so a bad map leaves the current state intact.
  auto next = std::make_unique<LevelSession>(*renderer_, world.levelPath(levelNumber), playerData_,
                                             enemies_, bosses_, progress_.abilities(),
                                             progress_.levelProgress(world.id, levelNumber));
  session_ = std::move(next);
  worldIndex_ = worldIndex;
  levelNumber_ = levelNumber;
  state_ = State::Playing;
  clearHitStop();
  progress_.setLastPlayed(world.id, levelNumber);
  saveDirty_ = true;
  toastTime_ = 0.f;

  camera_.setBounds(session_->level().widthPx(), session_->level().heightPx());
  const SDL_FPoint c = session_->player().renderCenter(0.f);
  camera_.snapTo(c.x, c.y);

  const std::string title = "Paper Panda - " + world.name + " - Level " + std::to_string(levelNumber);
  SDL_SetWindowTitle(window_.get(), title.c_str());
}

bool Game::startLevel(std::size_t worldIndex, int levelNumber) {
  try {
    loadLevel(worldIndex, levelNumber);
    return true;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Could not load level: %s\n", e.what());
    menuMessage_ = "Could not load that level (see console)";
    messageTime_ = 4.f;
    return false;
  }
}

void Game::leaveLevel() {
  if (saveDirty_) saveGame();
  const WorldDef& w = worlds_.worlds()[worldIndex_];
  // After a clear, point at the next level; otherwise at the one just left.
  int pre = progress_.levelComplete(w.id, levelNumber_) ? levelNumber_ : levelNumber_ - 1;
  pre = std::clamp(pre, 0, w.levelCount - 1);
  session_.reset();
  enterMenu(State::LevelSelect, pre);
}

bool Game::hasNextLevel() const {
  const WorldDef& world = worlds_.worlds()[worldIndex_];
  const int next = levelNumber_ + 1;
  return next <= world.levelCount && std::filesystem::exists(world.levelPath(next));
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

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

    // When gameplay is frozen (or in a menu), stop interpolating.
    float alpha = static_cast<float>(accumulator / kDt);
    if (state_ != State::Playing || hitStop_ > 0.f) alpha = 1.f;
    updateCamera(alpha, static_cast<float>(frame));
    render(alpha);
  }
  if (saveDirty_) saveGame();
}

void Game::handleEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_EVENT_QUIT) running_ = false;

    if (capturing_) {  // waiting for the player to press the new key or button
      if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        if (e.key.scancode == SDL_SCANCODE_ESCAPE) {
          finishCapture(nullptr);
        } else {
          const Binding b = Binding::key(e.key.scancode);
          finishCapture(&b);
        }
      } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button <= 5) {
        const Binding b = Binding::mouse(e.button.button);
        finishCapture(&b);
      } else if (e.type == SDL_EVENT_KEY_UP || e.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                 e.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        input_.processEvent(e);  // releases must still arrive, or keys would get stuck
      }
      continue;
    }

    input_.processEvent(e);
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST && state_ == State::Playing && session_) {
      enterMenu(State::Paused);  // alt-tabbing away pauses
    }

    // Temporary developer shortcuts (raw keys on purpose; not rebindable).
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
      if (e.key.scancode == SDL_SCANCODE_F1) debugOverlay_ = !debugOverlay_;
      if (e.key.scancode == SDL_SCANCODE_F4) debugBoxes_ = !debugBoxes_;
      if (e.key.scancode == SDL_SCANCODE_F11) {
        captureWindowSettings();  // remember the windowed size before going fullscreen
        settings_.fullscreen = !settings_.fullscreen;
        applySettings();
        saveDirty_ = true;
      }
      if (e.key.scancode == SDL_SCANCODE_F7) {
        progress_.debugUnlockAll = !progress_.debugUnlockAll;
        if (isMenu(state_)) enterMenu(state_, menu_.selected());  // refresh lock states
      }
      if (session_) {
        Player& p = session_->player();
        if (e.key.scancode == SDL_SCANCODE_F2) p.abilities().doubleJump = !p.abilities().doubleJump;
        if (e.key.scancode == SDL_SCANCODE_F3) p.abilities().sword = !p.abilities().sword;
        if (e.key.scancode == SDL_SCANCODE_F5) p.restoreHealth();
        if (e.key.scancode == SDL_SCANCODE_F6) p.abilities().boomerang = !p.abilities().boomerang;
      }
    }
  }
}

void Game::update(float dt) {
  toastTime_ = std::max(0.f, toastTime_ - dt);
  messageTime_ = std::max(0.f, messageTime_ - dt);
  updateAudio();
  if (state_ != State::Playing) clearHitStop();

  if (isMenu(state_) || state_ == State::Paused) {
    updateMenu();
    return;
  }

  if (input_.pressed(Action::Pause) || input_.keyPressed(SDL_SCANCODE_ESCAPE)) {
    if (state_ == State::Playing) {
      clearHitStop();
      enterMenu(State::Paused);
      return;
    }
    if (state_ == State::Dead || state_ == State::LevelComplete) {
      leaveLevel();
      return;
    }
  }

  switch (state_) {
    case State::LevelComplete:
      session_->updateEffects(dt);
      if (input_.pressed(Action::Interact)) {
        if (!hasNextLevel() || !startLevel(worldIndex_, levelNumber_ + 1)) leaveLevel();
      }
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
        camera_.setBoundsRect(session_->cameraBounds());
        const SDL_FPoint c = session_->player().renderCenter(0.f);
        camera_.snapTo(c.x, c.y);
        state_ = State::Playing;
      }
      return;
    case State::Playing:
      break;
    default:  // menu states are handled above
      return;
  }

  const WorldDef& world = worlds_.worlds()[worldIndex_];
  if (hitStop_ > 0.f) {  // impact freeze: the world holds still; presses are kept for afterwards
    hitStop_ = std::max(0.f, hitStop_ - dt);
    return;
  }
  input_.setHoldEdges(false);
  const LevelSession::Event event = session_->update(input_, dt);
  float stop = 0.f;
  for (const Sfx s : session_->takeSfx()) {
    audio_.play(s);
    stop = std::max(stop, hitStopFor(s));
  }
  if (stop > 0.f) {
    hitStop_ = stop;
    input_.endTick();           // this tick's presses are already used up: don't replay them
    input_.setHoldEdges(true);  // but keep any new ones until the freeze ends
  }

  // Everything the player finds is permanent the moment it happens.
  for (const auto& coin : session_->takeNewCoins()) {
    if (progress_.recordCoin(world.id, levelNumber_, coin.objectId, coin.value)) saveDirty_ = true;
  }
  for (const int id : session_->takeNewSecrets()) {
    if (progress_.recordSecret(world.id, levelNumber_, id)) saveDirty_ = true;
  }
  for (const int id : session_->takeNewBrokenWalls()) {
    if (progress_.recordBrokenWall(world.id, levelNumber_, id)) saveDirty_ = true;
  }
  if (const auto cp = session_->takeNewCheckpoint()) {
    progress_.setCheckpoint(world.id, levelNumber_, *cp);
    saveDirty_ = true;
  }

  switch (event) {
    case LevelSession::Event::Respawned: {
      const SDL_FPoint c = session_->player().renderCenter(0.f);
      camera_.snapTo(c.x, c.y);
      break;
    }
    case LevelSession::Event::ReachedExit:
      audio_.play(Sfx::LevelComplete);
      progress_.markLevelComplete(world.id, levelNumber_);
      state_ = State::LevelComplete;
      saveGame();
      break;
    case LevelSession::Event::AbilityUnlocked:
      if (session_->lastUnlocked()) {
        progress_.abilities().unlock(session_->lastUnlocked()->id);  // permanent
        state_ = State::AbilityIntro;
        introTime_ = 0.f;
      }
      saveGame();
      break;
    case LevelSession::Event::PlayerDied:
      state_ = State::Dead;
      deadTime_ = 0.f;
      break;
    case LevelSession::Event::CheckpointReached:
      toastMessage_ = "CHECKPOINT REACHED";
      toastTime_ = 2.0f;
      saveGame();
      break;
    case LevelSession::Event::BossDefeated:
      audio_.play(Sfx::BossDefeated);
      toastMessage_ = "BOSS DEFEATED!";
      toastTime_ = 3.5f;
      progress_.markBossDefeated(world.id, levelNumber_);
      saveGame();
      break;
    case LevelSession::Event::SecretFound:
      toastMessage_ = "SECRET FOUND!  (" + std::to_string(session_->secretsFound()) + "/" +
                      std::to_string(session_->secretsTotal()) + ")";
      toastTime_ = 2.5f;
      saveGame();
      break;
    case LevelSession::Event::None:
      break;
  }

  const float shake = session_->consumeShake();
  if (shake > 0.f) camera_.shake(shake, kShakeDuration);
  camera_.setBoundsRect(session_->cameraBounds());  // eases into / out of boss arenas
}

void Game::updateCamera(float alpha, float frameDt) {
  if (!session_) return;
  const SDL_FPoint c = session_->player().renderCenter(alpha);
  camera_.follow(c.x, c.y, frameDt);
  camera_.updateShake(frameDt);
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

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
    drawPanel(r, {"YOU DIED", "", "Press E to respawn   Esc: level select"});
  }
}

void Game::renderMenu(Renderer& r) {
  std::string title, footer;
  switch (state_) {
    case State::MainMenu:
      title = "PAPER PANDA";
      footer = "W/S: move   E or Space: select   Esc: quit";
      break;
    case State::WorldSelect:
      title = "SELECT WORLD";
      footer = "Coins: " + std::to_string(progress_.coins()) + "    Esc: back";
      break;
    case State::ConfirmNew:
      title = "ERASE PROGRESS?";
      footer = "The old save is archived first.   Esc: cancel";
      break;
    case State::LevelSelect:
      title = worlds_.worlds()[worldIndex_].name;
      footer = "Coins: " + std::to_string(progress_.coins()) + "    Esc: back";
      break;
    case State::Settings:
      title = "SETTINGS";
      footer = "A/D: change   E: select   Esc: back";
      break;
    case State::Controls:
      title = "CONTROLS";
      footer = capturing_ ? "Press a key or mouse button...   Esc: cancel" : "E: rebind   Esc: back";
      break;
    default:
      break;
  }
  if (progress_.debugUnlockAll) footer += "  [UNLOCK-ALL]";
  if (messageTime_ > 0.f) footer = menuMessage_;
  drawMenu(r, kLogicalW, kLogicalH, title, menu_, footer);
}

void Game::render(float alpha) {
  Renderer& r = *renderer_;
  r.beginFrame({235, 225, 200, 255});  // paper-ish background

  if (isMenu(state_) || !session_) {
    renderMenu(r);
    r.endFrame();
    return;
  }

  session_->render(r, camera_, pandaSheet_, alpha, debugBoxes_);

  const Player& player = session_->player();
  drawHud(r, player, progress_.coins(), kLogicalW, kLogicalH);
  if (toastTime_ > 0.f) {
    r.drawDebugText((static_cast<float>(kLogicalW) - static_cast<float>(toastMessage_.size() * 8)) * 0.5f,
                    14.f, toastMessage_);
  }
  if (const auto bs = session_->bossStatus()) {
    drawBossBar(r, kLogicalW, bs->name, bs->fraction, bs->reveal, bs->phase, bs->phaseCount);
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
    std::snprintf(line, sizeof line, "%s  L%02d  coins here: %d/%d",
                  worlds_.worlds()[worldIndex_].name.c_str(), levelNumber_, session_->coinsFound(),
                  session_->coinsTotal());
    r.drawDebugText(6.f, kTop + 36.f, line);
  }

  if (state_ == State::AbilityIntro) drawAbilityIntro(r, alpha);
  if (state_ == State::Dead) drawDeathScreen(r);
  if (state_ == State::Paused) {
    drawMenu(r, kLogicalW, kLogicalH, "PAUSED", menu_, "Esc: resume", MenuStyle::Panel);
  }
  if (state_ == State::LevelComplete) {
    const WorldDef& world = worlds_.worlds()[worldIndex_];
    std::vector<std::string> lines{"LEVEL COMPLETE", ""};
    lines.push_back("Coins: " + std::to_string(session_->coinsFound()) + "/" +
                    std::to_string(session_->coinsTotal()));
    if (levelNumber_ == world.levelCount) {
      lines.push_back(worldIndex_ + 1 < worlds_.worlds().size() ? "World complete! Next world unlocked."
                                                                 : "World complete!");
    }
    lines.emplace_back();
    lines.emplace_back(hasNextLevel() ? "E: next level   Esc: level select" : "E: level select");
    drawPanel(r, lines);
  }
  r.endFrame();
}

}  // namespace pp