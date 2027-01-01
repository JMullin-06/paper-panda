#include "core/Game.hpp"

#include "ui/Hud.hpp"
#include "ui/SelectMenus.hpp"
#include "ui/screens/LevelSelectScreen.hpp"
#include "ui/screens/MapScreen.hpp"
#include "ui/screens/PandaPreview.hpp"
#include "ui/screens/PlaceScreens.hpp"
#include "ui/screens/ScreenText.hpp"
#include "ui/screens/SettingsScreens.hpp"
#include "ui/screens/ShopScreen.hpp"

#include <fstream>
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>

namespace pp {

namespace {
constexpr const char* kPandaSheetPath = "assets/sprites/panda.png";
constexpr const char* kHubSheetPath = "assets/sprites/panda_hub.png";
constexpr const char* kHubMapPath = "assets/hub/hub.tmj";
constexpr const char* kWorldsPath = "assets/data/worlds.json";
constexpr const char* kAnimationsPath = "assets/data/panda_animations.json";
constexpr const char* kWeaponsPath = "assets/data/weapons.json";
constexpr const char* kEnemiesPath = "assets/data/enemies.json";
constexpr const char* kBossesPath = "assets/data/bosses.json";
constexpr const char* kSoundsPath = "assets/data/sounds.json";
constexpr const char* kThemesPath = "assets/data/themes.json";
constexpr const char* kMapArtPath = "assets/ui/map";
constexpr float kMapRevealTime = 1.2f; // seconds for a new piece to arrive
constexpr const char* kItemsPath = "assets/data/items.json";
constexpr const char* kMenuArtPath = "assets/ui";
constexpr const char* kLoginPagePath = "assets/ui/login_page.png";
constexpr const char* kRegisterPagePath = "assets/ui/register_page.png";

constexpr float kIntroRiseTime = 0.6f;    // icon floats up over the panda
constexpr float kIntroPanelDelay = 0.6f;  // the tutorial panel appears after the icon rises
constexpr float kShakeDuration = 0.12f;
constexpr float kRespawnDelay = 0.8f;     // death screen shows its prompt after this
constexpr float kDeathFadeTime = 0.6f;
constexpr float kCompleteDelay = 0.4f;    // stray attack keys don't pick a level-complete button

// A label centred near the bottom of the HUB, as drawn by Renderer::drawLabel.
SDL_FRect hubPromptRect(const std::string& prompt) {
  const float w = static_cast<float>(prompt.size() * 8);
  return {(Game::kLogicalW - w) * 0.5f - 3.f, Game::kLogicalH - 36.f, w + 6.f, 12.f};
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
    case Sfx::BossDefeated: return 0.45f;  // the killing blow on a boss
    default: return 0.f;
  }
}
}  // namespace

Game::Game(std::filesystem::path savePath, platform::Rules rules, SaveStorage* storage,
           platform::PageScreen* page, account::AccountService* accounts)
    : rules_(rules), storage_(storage ? *storage : platform::saveStorage()),
      page_(page ? *page : platform::pageScreen()),
      accounts_(accounts ? *accounts : platform::accountService()) {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
  }
  // A browser canvas is drawn at the screen's own resolution, or it looks soft on a 2x display.
  SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
  if (!rules_.ownsWindow) flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
  window_.reset(SDL_CreateWindow("Paper Panda", 1280, 720, flags));
  if (!window_) {
    throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
  }
  // Below the drawing resolution text breaks up, and whole-number scaling shows nothing at all.
  if (rules_.ownsWindow) SDL_SetWindowMinimumSize(window_.get(), kLogicalW, kLogicalH);
  renderer_ = std::make_unique<Renderer>(window_.get(), kLogicalW, kLogicalH);
  uiThemes_ = std::make_unique<UiThemes>(*renderer_, kMenuArtPath);
  audio_.init(kSoundsPath);  // optional: failure just means no sound

  playerData_.animations = AnimationSet::load(kAnimationsPath);
  playerData_.sword = SwordConfig::load(kWeaponsPath);
  playerData_.boomerang = BoomerangConfig::load(kWeaponsPath);
  playerData_.weapons = WeaponCatalog::load(kWeaponsPath);
  enemies_ = EnemyDatabase::load(kEnemiesPath);
  bosses_ = BossDatabase::load(kBossesPath);
  themes_ = ThemeDatabase::load(kThemesPath);
  items_ = ItemDatabase::load(kItemsPath);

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
  mapArt_ = std::make_unique<screens::MapArt>(*renderer_, kMapArtPath, worlds_);
  hubSheet_ = renderer_->loadSpriteSheet(kHubSheetPath, 32, 32);
  if (hubSheet_.columns() < hub::HubSession::kSpriteFrames) {
    throw std::runtime_error(std::string(kHubSheetPath) + " has too few frames");
  }
  hub_ = std::make_unique<hub::HubSession>(*renderer_, kHubMapPath);

  save_ = SaveFile(savePath.empty() ? SaveFile::defaultPath() : std::move(savePath), &storage_);
  std::printf("Save file: %s\n", save_.path().string().c_str());  // information, not an error
  if (accounts_.available()) {
    applySettings();  // the defaults, until there is a save to read
    loginPage_ = renderer_->loadImage(kLoginPagePath);
    registerPage_ = renderer_->loadImage(kRegisterPagePath);
    account_ = std::make_unique<screens::AccountScreen>(accounts_);
    state_ = State::SessionCheck;
    anonymousSave_ = save_.path();
    sync_ = std::make_unique<account::CloudSync>(
        accounts_, anonymousSave_.parent_path() / "accounts", &storage_,
        [this](const ProgressState& p) { return hasProgress(p); });
  } else {
    startPlaying();
  }
}

void Game::startPlaying() {
  const SaveFile::LoadResult loaded = save_.load();
  // Storage that can't be read matters more than anything the files said.
  const std::string notice =
      storage_.readable() ? loaded.message : "Can't reach your saves - progress won't be kept";
  enterGame(loaded.data, notice);  // the defaults if there was nothing to load
}

void Game::enterGame(const SaveData& data, const std::string& notice) {
  if (!notice.empty()) {  // e.g. a recovered save: say so where the game starts
    menuMessage_ = toastMessage_ = notice;
    messageTime_ = toastTime_ = 8.f;
  }
  session_.reset();  // this may replace a game in progress
  backdrop_.reset();
  applySave(data);
  playing_ = true;
  worldIndex_ = 0;
  levelNumber_ = 1;
  hub_ = std::make_unique<hub::HubSession>(*renderer_, kHubMapPath);
  enterHub();
}

bool Game::hasProgress(const ProgressState& progress) const {
  ProgressState copy = progress;
  copy.grantMapPieces(worlds_);  // the pieces everyone starts with don't count
  return copy.hasProgress();
}

void Game::showCloudPage(State state) {
  screens::CloudPage page;
  if (state == State::SaveConflict) {
    page = {"Two different saves",
            "This device and your account have both changed since they last matched. "
            "Which should be kept?",
            {"Use cloud save", "Keep this device's"}};
  } else if (state == State::ImportSave) {
    page = {"Bring your progress?",
            "This browser has a game saved from before you had an account. Add it to this account?",
            {"Import it", "Start fresh"}};
  } else if (sync_->phase() == account::CloudSync::Phase::LoadFailed) {
    page = {"Can't load your save", "Check your connection or reload the page, then try again.", {"Try again"}};
  } else {
    page = {"One moment", "Loading your save...", {}};
  }
  if (state_ == state && page.message == cloudPage_.message) return;  // keeps the selection
  state_ = state;
  cloudPage_ = std::move(page);
  capturing_ = false;
  std::vector<MenuItem> items;
  for (const std::string& label : cloudPage_.buttons) items.push_back({label, "", true});
  menu_.setItems(std::move(items));
  nav_.reset();
}

void Game::updateSync(float dt) {
  using Phase = account::CloudSync::Phase;
  sync_->update(dt);
  switch (sync_->phase()) {
    case Phase::Idle: return;
    case Phase::Loading:
    case Phase::LoadFailed: showCloudPage(State::CloudLoad); return;
    case Phase::Conflict:
      if (state_ != State::SaveConflict) {
        if (playing_ && saveDirty_) saveGame();
        showCloudPage(State::SaveConflict);
      }
      return;
    case Phase::SignedOut: leaveSession("Your login ended. Please log in again"); return;
    case Phase::Ready: break;
  }

  if (const std::optional<SaveData> data = sync_->takeData()) {
    const bool offer = std::filesystem::exists(importMarker()) && sync_->cloudEmpty();
    if (offer) {
      const SaveFile::LoadResult old = SaveFile{anonymousSave_, &storage_}.load();
      if (hasProgress(old.data.progress)) {
        fresh_ = *data;
        showCloudPage(State::ImportSave);
        return;
      }
    }
    clearImportMarker();
    enterGame(*data, storage_.readable() ? "" : "Can't keep a copy here - stay online");
  } else if (state_ == State::SaveConflict || (state_ == State::CloudLoad && playing_)) {
    // Nothing new to show: back to the game that was interrupted.
    if (session_) enterMenu(State::Paused);
    else enterHub();
  }

  if (sync_->takeRejected()) {
    menuMessage_ = toastMessage_ = "Couldn't save to your account";
    messageTime_ = toastTime_ = 4.f;
  }
  if (sync_->offline() && !offlineTold_) {
    menuMessage_ = toastMessage_ = "Offline - saved on this device";
    messageTime_ = toastTime_ = 4.f;
  }
  offlineTold_ = sync_->offline();
}

void Game::updateCloudPage() {
  if (cloudPage_.buttons.empty()) return;
  const NavResult nav = nav_.updateSpatial(menu_, screens::cloudButtonRects(cloudPage_.buttons.size()),
                                           navKeys(true), input_.pointer());
  if (nav.moved) audio_.play(Sfx::MenuMove);
  if (!nav.activated) return;
  audio_.play(Sfx::MenuSelect);
  const bool first = menu_.selected() == 0;
  if (state_ == State::CloudLoad) {
    sync_->retryLoad();
  } else if (state_ == State::SaveConflict) {
    if (first) sync_->keepCloud();
    else sync_->keepDevice();
  } else if (state_ == State::LogOut) {
    if (logOutStep_ == LogOutStep::NotSaved) {
      if (first) {
        stayLoggedIn();
      } else {
        showLogOutStep(LogOutStep::Asking);
      }
    } else if (first) {
      showLogOutStep(LogOutStep::Asking);
    } else {
      stayLoggedIn();
    }
  } else {
    const SaveData data = first ? SaveFile{anonymousSave_, &storage_}.load().data : *fresh_;
    fresh_.reset();
    clearImportMarker();
    enterGame(data, "");
    if (first) saveGame();  // into the account's own file, and from there to the server
  }
}

void Game::clearImportMarker() {
  std::error_code ignored;
  if (std::filesystem::remove(importMarker(), ignored)) storage_.commit();
}

void Game::startLogOut() {
  if (saveDirty_) saveGame();
  sync_->flush();
  showLogOutStep(LogOutStep::Saving);
}

void Game::showLogOutStep(LogOutStep step) {
  logOutStep_ = step;
  state_ = State::LogOut;
  switch (step) {
    case LogOutStep::Saving: cloudPage_ = {"Logging out", "Saving your progress...", {}}; break;
    case LogOutStep::NotSaved:
      cloudPage_ = {"Not saved yet",
                    "Your latest progress can't reach your account. It will stay in this browser.",
                    {"Stay logged in", "Log out anyway"}};
      break;
    case LogOutStep::Asking:
      cloudPage_ = {"Logging out", "One moment...", {}};
      accounts_.takeResult();  // nothing old may answer for this
      accounts_.logOut();
      break;
    case LogOutStep::Failed:
      cloudPage_ = {"Still logged in", "The server can't be reached, so you have not been logged out.",
                    {"Try again", "Stay logged in"}};
      break;
  }
  std::vector<MenuItem> items;
  for (const std::string& label : cloudPage_.buttons) items.push_back({label, "", true});
  menu_.setItems(std::move(items));
  nav_.reset();
}

void Game::updateLogOut(float dt) {
  if (logOutStep_ == LogOutStep::Saving || logOutStep_ == LogOutStep::NotSaved) {
    sync_->update(dt);
    if (sync_->phase() == account::CloudSync::Phase::SignedOut) {
      leaveSession("");  // the login had already ended; the local copy is kept
      return;
    }
    if (sync_->allSent()) {
      showLogOutStep(LogOutStep::Asking);
    } else if (logOutStep_ == LogOutStep::Saving && sync_->stuck()) {
      showLogOutStep(LogOutStep::NotSaved);
    }
  } else if (logOutStep_ == LogOutStep::Asking) {
    if (const std::optional<account::Result> result = accounts_.takeResult()) {
      if (result->outcome != account::Outcome::LoggedOut) {
        showLogOutStep(LogOutStep::Failed);
        return;
      }
      if (sync_->allSent()) sync_->forget();  // otherwise kept, for this account only
      leaveSession("");
      return;
    }
  }
  updateCloudPage();
}

void Game::stayLoggedIn() {
  if (session_) {
    openPause(screens::PauseAction::LogOut);
  } else {
    enterHub();
  }
}

void Game::leaveSession(const std::string& notice) {
  if (playing_ && saveDirty_) saveGame();  // kept for when this account is back
  playing_ = saveDirty_ = false;
  session_.reset();
  backdrop_.reset();
  // Nothing of this player may show in the next one's game.
  progress_ = ProgressState{};
  settings_ = Settings{};
  input_.resetToDefaults();
  applyCosmetic();
  applySettings();
  clock_ = hub::TimeOfDay{};
  hub_ = std::make_unique<hub::HubSession>(*renderer_, kHubMapPath);
  worldIndex_ = 0;
  levelNumber_ = 1;
  invTab_ = screens::InvTab::Melee;
  shopSection_ = screens::ShopSection::Skins;
  mapFromInventory_ = false;
  mapReveal_ = screens::MapReveal{};
  mapPiecesSeen_.clear();
  hubPress_.reset();
  menuMessage_.clear();
  toastMessage_.clear();
  cloudPage_ = {};
  menu_.setItems({});
  fresh_.reset();
  capturing_ = offlineTold_ = false;
  toastTime_ = messageTime_ = 0.f;
  // The form is about to take the keyboard. A key still down, such as the Enter that confirmed
  // logout, would be released on the form, and its next press here taken for a repeat.
  SDL_ResetKeyboard();
  account_ = std::make_unique<screens::AccountScreen>(accounts_, notice);
  state_ = State::SessionCheck;
}

void Game::applySave(const SaveData& data) {
  progress_ = data.progress;
  settings_ = data.settings;
  BindingTable bindings = data.bindings;
  if (rules_.reservesBrowserKeys) {  // e.g. a desktop save with Ctrl bound
    for (auto& list : bindings) {
      std::erase_if(list, [](const Binding& b) {
        return platform::isBrowserKey(static_cast<SDL_Scancode>(b.code));
      });
    }
  }
  input_.applySavedBindings(bindings);
  applyCosmetic();
  progress_.grantMapPieces(worlds_);
  rememberMapPieces();
  applySettings();
  saveDirty_ = false;  // nothing done before this belongs in the save
}

Game::~Game() {
  audio_.shutdown();  // the audio stream must close before SDL_Quit
  backdrop_.reset();
  session_.reset();             // level textures + physics bodies first
  hub_.reset();
  hubSheet_ = SpriteSheet{};
  pandaSheet_ = SpriteSheet{};  // then our textures, while the renderer is alive
  mapArt_.reset();
  levelArt_.reset();
  uiThemes_.reset();
  loginPage_ = Texture{};
  registerPage_ = Texture{};
  renderer_.reset();
  window_.reset();
  SDL_Quit();
}

void Game::applySettings() {
  settings_.sanitize();
  // In a browser, fullscreen belongs to the page and needs a key press or click, so the saved
  // choice can't be applied at start-up. It is left alone for the desktop.
  if (rules_.ownsWindow) {
    SDL_SetWindowFullscreen(window_.get(), settings_.fullscreen);
    if (!settings_.fullscreen) {
      SDL_SetWindowSize(window_.get(), settings_.windowWidth, settings_.windowHeight);
    }
  }
  // Without VSync the browser build would stop following the display's frames. The saved
  // choice is left alone for the desktop.
  renderer_->setVSync(!rules_.ownsWindow || settings_.vsync);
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
  const bool ducked = isPanel(state_) || state_ == State::Dead ||
                      state_ == State::AbilityIntro ||
                      state_ == State::MapPieceReward || (session_ && isMenu(state_));
  if (ducked != musicDucked_) {
    musicDucked_ = ducked;
    audio_.setDucked(ducked);
  }
}

void Game::toggleFullscreen() {
  if (!rules_.ownsWindow) {
    page_.setFullscreen(!page_.fullscreen());
    return;
  }
  captureWindowSettings();  // remember the windowed size before going fullscreen
  settings_.fullscreen = !settings_.fullscreen;
  applySettings();
  saveDirty_ = true;
}

Settings Game::shownSettings() const {
  Settings shown = settings_;
  if (!rules_.ownsWindow) shown.fullscreen = page_.fullscreen();
  return shown;
}

void Game::captureWindowSettings() {
  if (!rules_.ownsWindow) return;  // the page's size is not the player's choice of window
  if (SDL_GetWindowFlags(window_.get()) & SDL_WINDOW_FULLSCREEN) return;  // keep the windowed size
  int w = 0, h = 0;
  if (SDL_GetWindowSize(window_.get(), &w, &h) && w > 0 && h > 0) {
    settings_.windowWidth = w;
    settings_.windowHeight = h;
  }
}

bool Game::saveGame() {
  // Before the save is loaded, writing would replace it with an empty one (a hidden tab flushes).
  if (!playing_) return true;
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
    if (sync_) sync_->changed(data);
    return true;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Could not save: %s\n", e.what());
    showSaveFailure();
    return false;
  }
}

void Game::showSaveFailure() {
  toastMessage_ = "COULD NOT SAVE (see console)";
  toastTime_ = 4.f;
  menuMessage_ = toastMessage_;  // menus show this one instead
  messageTime_ = 4.f;
}

void Game::updateSaving(float dt) {
  if (storage_.takeFailure()) {
    saveDirty_ = true;  // try again
    unsavedTime_ = 0.f;
    showSaveFailure();
  }
  if (!saveDirty_ || rules_.autosaveSeconds <= 0.f) {
    unsavedTime_ = 0.f;
    return;
  }
  unsavedTime_ += dt;
  if (unsavedTime_ >= rules_.autosaveSeconds) {
    unsavedTime_ = 0.f;  // also after a failure, so it isn't retried every frame
    saveGame();
  }
}

void Game::flush() {
  if (saveDirty_) saveGame();
  if (sync_ && playing_) sync_->hidden();
}

void Game::openPause(screens::PauseAction focus) {
  // Log out is the last row, which pauseRow() does not know about.
  const bool logOut = focus == screens::PauseAction::LogOut;
  const int last = static_cast<int>(screens::pauseEntriesFor(session_ != nullptr, sync_ != nullptr).size()) - 1;
  enterMenu(State::Paused, logOut ? last : screens::pauseRow(session_ != nullptr, focus));
}

void Game::resume() {
  hubPress_.reset();
  state_ = session_ ? State::Playing : State::Hub;
  nav_.reset();
}

void Game::activatePause(screens::PauseAction action) {
  using screens::PauseAction;
  switch (action) {
    case PauseAction::Resume: resume(); break;
    case PauseAction::Restart: restartFromCheckpoint(); break;
    case PauseAction::NewGame: enterMenu(State::ConfirmNew, screens::kNewGameCancel); break;
    case PauseAction::Inventory: openInventoryTab(screens::InvTab::Melee); break;
    case PauseAction::Settings: enterMenu(State::Settings); break;
    case PauseAction::ReturnToHub: enterHub(); break;
    case PauseAction::LogOut: enterMenu(State::ConfirmLogOut, screens::kLogOutCancel); break;
    case PauseAction::Quit: running_ = false; break;  // shutdown() saves on the way out
  }
}

void Game::usePlace(hub::Place place) {
  audio_.play(Sfx::MenuSelect);
  switch (place) {
    case hub::Place::Colosseum: enterMenu(State::Colosseum); break;
    case hub::Place::Shop:
        openShopSection(screens::ShopSection::Skins);
        break;
    case hub::Place::Ancient: enterMenu(State::Ancient); break;
    case hub::Place::Boat:
      audio_.play(Sfx::Sail);
      mapFromInventory_ = false;
      enterMenu(State::Map, static_cast<int>(worldIndex_));
      break;
  }
}

void Game::startNewGame() {
  if (progress_.hasProgress()) {  // safety net; an empty save must not overwrite an older copy
    if (saveDirty_) saveGame();
    save_.archive("before-new-game");
  }
  if (sync_) sync_->newGame();  // the server keeps a copy of what this replaces
  progress_ = ProgressState{};  // settings and key bindings live outside it
  progress_.grantMapPieces(worlds_);
  applyCosmetic();
  rememberMapPieces();
  worldIndex_ = 0;
  levelNumber_ = 1;
  hub_ = std::make_unique<hub::HubSession>(*renderer_, kHubMapPath);  // back to the spawn
  saveDirty_ = true;
  enterHub();  // writes the fresh save
}

// ---------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------

void Game::adjustSetting(int index, int dir, bool confirm) {
  const auto rows = screens::settingsRows(rules_.ownsWindow);
  const screens::SettingsRow row = rows.at(static_cast<std::size_t>(index));
  if (row == screens::kRowFullscreen && (dir != 0 || confirm)) {
    if (!rules_.ownsWindow) {  // the page's state, not a setting: nothing to save
      page_.setFullscreen(!page_.fullscreen());
      audio_.play(Sfx::MenuMove);
      return;  // updateMenu redraws the row once the browser has answered
    }
    captureWindowSettings();  // remember the windowed size before going fullscreen
  }

  switch (screens::adjustSetting(settings_, row, dir, confirm)) {
    case screens::SettingsEffect::None: return;
    case screens::SettingsEffect::OpenControls: enterMenu(State::Controls, 0); return;
    case screens::SettingsEffect::Back: leaveSettings(); return;
    case screens::SettingsEffect::Volume: applyAudioSettings(); break;  // sliders act at once
    case screens::SettingsEffect::Display: applySettings(); break;
  }
  if (rules_.autosaveSeconds > 0.f) saveGame();
  else saveDirty_ = true;
  audio_.play(Sfx::MenuMove);         // doubles as a volume preview
  enterMenu(State::Settings, index);  // rebuild the rows so the values refresh
}

Loadout Game::currentLoadout() const {
  return progress_.loadout(playerData_.movement.maxHealth, items_);
}

void Game::applyCosmetic() {
  SDL_Color tint{255, 255, 255, 255};
  if (const CosmeticDef* c = items_.cosmetic(progress_.equippedCosmetic())) tint = c->tint;
  renderer_->setSpriteTint(pandaSheet_, tint);
  renderer_->setSpriteTint(hubSheet_, tint);
}

screens::InventoryData Game::inventoryData() const {
  return {progress_, items_, playerData_.weapons, worlds_, playerData_.movement.maxHealth};
}

void Game::openInventoryTab(screens::InvTab tab) {
    const auto tabs = screens::inventoryTabs(inventoryData());
    // A tab with nothing unlocked isn't shown, so open the first one that is.
    invTab_ = std::find(tabs.begin(), tabs.end(), tab) != tabs.end() ? tab : tabs.front();
    messageTime_ = 0.f;
    enterMenu(State::Inventory, 0);
}

void Game::equipFromInventory(int row) {
  const auto entries = screens::inventoryEntries(invTab_, inventoryData());
  const screens::InvEntry& entry = entries[static_cast<std::size_t>(row)];
  if (entry.id == screens::kAdventureMapId) {
    openMapFromInventory();
    return;
  }
  if (!screens::equipEntry(invTab_, entry, progress_, playerData_.weapons))
      return;
  audio_.play(Sfx::Equip);
  applyCosmetic();
  if (session_) session_->applyLoadout(currentLoadout());  // takes effect at once, even mid-level
  saveGame();
  enterMenu(State::Inventory, row);
}

void Game::openMapFromInventory() {
  mapFromInventory_ = true;
  messageTime_ = 0.f;
  enterMenu(State::Map, static_cast<int>(worldIndex_));
}

void Game::leaveMap() {
  if (mapFromInventory_) openInventoryTab(screens::InvTab::Items);  // the map is its first row
  else enterHub();
}

void Game::rememberMapPieces() {
  mapPiecesSeen_ = progress_.mapPieces();
  mapReveal_ = {};
}

void Game::openShopSection(screens::ShopSection section) {
    shopSection_ = section;
    messageTime_ = 0.f;
    enterMenu(State::Shop, 0);
}

void Game::buyItem(int row) {
    const auto entries = screens::shopEntries(shopSection_, progress_, items_);
    if (row < 0 || row >= static_cast<int>(entries.size()))
        return;
    const screens::Purchase purchase =
        screens::buy(entries[static_cast<std::size_t>(row)], progress_, items_);
    if (purchase.message.empty())
        return;
    menuMessage_ = purchase.message;
    messageTime_ = 2.5f;
    if (!purchase.bought)
        return;
    if (session_)
        session_->applyLoadout(currentLoadout()); // takes effect at once, even mid-level
    audio_.play(Sfx::Coin);
    saveGame();
    enterMenu(State::Shop, row);
}

void Game::leaveInventory() {
  if (saveDirty_) saveGame();
  openPause(screens::PauseAction::Inventory);
}

std::string Game::keyName(Action a) const { return screens::keyName(input_, a); }

void Game::leaveSettings() {
  if (saveDirty_) saveGame();
  openPause(screens::PauseAction::Settings);
}

void Game::leaveControls() {
  capturing_ = false;
  if (saveDirty_) saveGame();
  enterMenu(State::Settings, screens::settingsIndex(screens::kRowControls, rules_.ownsWindow));
}

void Game::finishCapture(const Binding* binding) {
  audio_.play(Sfx::MenuSelect);
  capturing_ = false;
  messageTime_ = 0.f;  // a refused key's message is done with
  if (binding) rebind(captureAction_, *binding);
  enterMenu(State::Controls, static_cast<int>(captureAction_));
}

void Game::rebind(Action action, const Binding& key) {
  const RebindResult result = input_.rebind(action, key);
  if (result.conflict) {
    const char* other = screens::actionLabel(*result.conflict);
    menuMessage_ = std::string(result.applied ? "Swapped with \"" : "That key is needed by \"") + other + "\"";
    messageTime_ = 3.f;
  }
  if (result.applied) saveDirty_ = true;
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

void Game::enterHub() {
  if (saveDirty_) saveGame();
  if (session_ || isMenu(state_)) fade_.start();
  backdrop_.reset();
  session_.reset();
  state_ = State::Hub;
  hubPress_.reset();
  nav_.reset();
  camera_.setBounds(hub_->widthPx(), hub_->heightPx());
  camera_.snapTo(hub_->focus().x, hub_->focus().y);
  SDL_SetWindowTitle(window_.get(), "Paper Panda");
}

void Game::enterMenu(State menuState, int selected) {
  if (!isMenu(menuState) && !isPanel(menuState)) return;
  const int scroll = menuState == state_ ? menu_.first() : 0;  // a rebuilt screen stays put
  if (menuState != state_ && (menuState == State::Map || menuState == State::LevelSelect)) fade_.start();
  state_ = menuState;
  if (!isPanel(menuState)) SDL_SetWindowTitle(window_.get(), "Paper Panda");

  std::vector<MenuItem> items;
  switch (menuState) {
    case State::Paused:
      items = screens::pauseItems(session_ != nullptr, sync_ != nullptr);
      break;
    case State::Inventory:
      items = screens::inventoryMenu(invTab_, inventoryData());
      break;
    case State::Shop:
        items = screens::shopMenu(shopSection_, progress_, items_);
        break;
    case State::Settings:
      items = screens::settingsItems(shownSettings(), rules_.ownsWindow);
      shownFullscreen_ = !rules_.ownsWindow && page_.fullscreen();
      break;
    case State::Controls:
      items = screens::controlsItems(input_, capturing_ ? std::optional<Action>(captureAction_) : std::nullopt);
      break;
    case State::ConfirmNew:
      items = screens::newGameItems();
      break;
    case State::ConfirmLogOut:
      items = screens::logOutItems();
      break;
    case State::Colosseum:
    case State::Ancient:
      items = {{"Leave", "", true}};
      break;

    case State::Map:
      items = screens::mapItems(worlds_, progress_);
      break;

    case State::LevelSelect:
      items = screens::levelItems(worlds_.worlds()[worldIndex_], progress_);
      break;
    default:
      break;
  }
  // The level select sits in front of its island's scenery. A map opened mid-level keeps the
  // level's own backdrop for when you return to it.
  if (menuState == State::Map) {
    if (!session_) backdrop_.reset();
    std::vector<std::size_t> arrived;
    for (std::size_t i = 0; i < worlds_.worlds().size(); ++i) {
      const std::string& piece = worlds_.worlds()[i].mapPiece;
      if (progress_.ownsMapPiece(piece) && mapPiecesSeen_.insert(piece).second) arrived.push_back(i);
    }
    if (!arrived.empty()) mapReveal_ = {std::move(arrived), 0.f};
  }
  if (menuState == State::LevelSelect) {
    backdrop_.reset();
    levelArt_.reset();
    const WorldDef& world = worlds_.worlds()[worldIndex_];
    if (const ThemeDef* theme = themes_.find(themes_.themeFor(world.id, 1))) {
      backdrop_ = std::make_unique<Backdrop>(*renderer_, *theme, kLogicalW, kLogicalH);
      if (!theme->select.art.empty()) {
        levelArt_ = std::make_unique<screens::LevelSelectArt>(*renderer_, theme->select,
                                                              world.levelCount);
      }
    }
  }
  menu_.setItems(std::move(items), selected);
  menu_.setFirst(scroll);
  menu_.showSelected(layoutMenu(menu_, menuFrame()).capacity);
  nav_.reset();
}

void Game::updateMenu() {
  if (capturing_) return;  // handleEvents owns the keyboard while we wait for a key

  // The page's button, Escape or the browser can change fullscreen under the menu.
  if (state_ == State::Settings && !rules_.ownsWindow && shownFullscreen_ != page_.fullscreen()) {
    enterMenu(State::Settings, menu_.selected());
  }

  // Arrow keys, Enter and Esc always work, so rebinding can never lock you out of the menus.
  const bool back = pausePressed();
  NavResult nav;
  if (back) audio_.play(Sfx::MenuBack);
  else nav = navigate(true);
  const bool confirm = nav.activated;

  switch (state_) {
    case State::ConfirmLogOut:
      if (back || (confirm && menu_.selected() == screens::kLogOutCancel)) {
        openPause(screens::PauseAction::LogOut);
      } else if (confirm) {
        startLogOut();
      }
      break;

    case State::ConfirmNew:
      if (back || (confirm && menu_.selected() == screens::kNewGameCancel)) {
        openPause(screens::PauseAction::NewGame);
      } else if (confirm) {
        startNewGame();
      }
      break;

    case State::Map:
      mapReveal_.progress =
          std::min(1.f, mapReveal_.progress + static_cast<float>(kDt) / kMapRevealTime);
      if (back || (confirm && menu_.selected() == static_cast<int>(menu_.items().size()) - 1)) {
        leaveMap();
      } else if (confirm && session_) {  // view only: you can't sail from inside a level
        menuMessage_ = "Return to the HUB to set sail.";
        messageTime_ = 2.5f;
      } else if (confirm) {
        worldIndex_ = static_cast<std::size_t>(menu_.selected());
        enterMenu(State::LevelSelect, firstOpenLevel(worldIndex_));
      }
      break;

    case State::LevelSelect:
      if (back || (confirm && menu_.selected() == static_cast<int>(menu_.items().size()) - 1)) {
        enterMenu(State::Map, static_cast<int>(worldIndex_));
      } else if (confirm) {
        startLevel(worldIndex_, menu_.selected() + 1);
      }
      break;

    case State::Paused:
      if (back) {
        resume();
      } else if (confirm) {
        const auto entries = screens::pauseEntriesFor(session_ != nullptr, sync_ != nullptr);
        activatePause(entries[static_cast<std::size_t>(menu_.selected())].action);
      }
      break;

    case State::Inventory: {
        const auto tabs = screens::inventoryTabs(inventoryData());
        const int entries =
            static_cast<int>(screens::inventoryEntries(invTab_, inventoryData()).size());
        const int row = menu_.selected();
        if (back) {
            leaveInventory();
        } else if (nav.direction != 0) { // left / right change tab, skipping hidden ones
            const int count = static_cast<int>(tabs.size());
            const int open =
                static_cast<int>(std::find(tabs.begin(), tabs.end(), invTab_) - tabs.begin());
            openInventoryTab(
                tabs[static_cast<std::size_t>((open + nav.direction + count) % count)]);
        } else if (confirm) {
            if (row < entries)
                equipFromInventory(row);
            else if (row == entries)
                leaveInventory();
            else
                openInventoryTab(tabs[static_cast<std::size_t>(row - entries - 1)]);
        }
      break;
    }

    case State::Shop: {
        const int entries =
            static_cast<int>(screens::shopEntries(shopSection_, progress_, items_).size());
        const int row = menu_.selected();
        if (back || (confirm && row == entries)) {
            enterHub();
        } else if (nav.direction != 0) {
            const int section =
                (static_cast<int>(shopSection_) + nav.direction + screens::kShopSections) %
                screens::kShopSections;
            openShopSection(static_cast<screens::ShopSection>(section));
        } else if (confirm) {
            if (row < entries)
                buyItem(row);
            else
                openShopSection(static_cast<screens::ShopSection>(row - entries - 1));
        }
        break;
    }

    case State::Colosseum:
    case State::Ancient:
      if (back || confirm) resume();
      break;

    case State::Settings:
      if (back) leaveSettings();
      else if (const int dir = nav.clicked ? nav.valueSide : nav.direction; dir != 0 || confirm) {
        adjustSetting(menu_.selected(), dir, confirm);
      }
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
// Navigation shared by menus and overlays
// ---------------------------------------------------------------------------

NavKeys Game::navKeys(bool jumpConfirms) const {
  const auto edge = [&](Action a, SDL_Scancode alt) { return input_.pressed(a) || input_.keyPressed(alt); };
  NavKeys keys;
  keys.up = edge(Action::MoveUp, SDL_SCANCODE_UP);
  keys.down = edge(Action::MoveDown, SDL_SCANCODE_DOWN);
  keys.left = edge(Action::MoveLeft, SDL_SCANCODE_LEFT);
  keys.right = edge(Action::MoveRight, SDL_SCANCODE_RIGHT);
  keys.confirm = input_.pressed(Action::Interact) || (jumpConfirms && input_.pressed(Action::Jump)) ||
                 input_.keyPressed(SDL_SCANCODE_RETURN) || input_.keyPressed(SDL_SCANCODE_KP_ENTER);
  return keys;
}

NavResult Game::navigate(bool jumpConfirms) {
  NavKeys keys = navKeys(jumpConfirms);
  NavResult result;
  if (state_ == State::Inventory || state_ == State::Shop) {
      const bool shop = state_ == State::Shop;
      const int before = menu_.selected();
      int entries = 0;
      std::vector<SDL_FRect> areas;
      if (shop) {
          entries = static_cast<int>(screens::shopEntries(shopSection_, progress_, items_).size());
          areas = screens::shopHitRects(entries, before);
      } else {
          entries = static_cast<int>(screens::inventoryEntries(invTab_, inventoryData()).size());
          areas = screens::inventoryHitRects(
              entries, before, static_cast<int>(screens::inventoryTabs(inventoryData()).size()));
      }
      NavKeys confirmOnly;
      confirmOnly.confirm = keys.confirm;
      result = nav_.updateSpatial(menu_, areas, confirmOnly, input_.pointer());
      if (keys.up != keys.down) {
          menu_.select(screens::stepTabbedRow(menu_.selected(), keys.down ? 1 : -1, entries));
      }
      result.direction = (keys.right ? 1 : 0) - (keys.left ? 1 : 0);
      result.moved = menu_.selected() != before;
  } else if (state_ == State::Map) {
      result = nav_.updateSpatial(menu_, screens::mapHitRects(worlds_), keys, input_.pointer());
  } else if (state_ == State::LevelSelect) {
      const auto areas = screens::levelHitRects(worlds_.worlds()[worldIndex_].levelCount);
      result = nav_.updateSpatial(menu_, areas, keys, input_.pointer());
  } else {
      result = nav_.update(menu_, menuFrame(), keys, input_.pointer());
  }
  if (result.moved) audio_.play(Sfx::MenuMove);
  if (result.blocked) audio_.play(Sfx::MenuBack);
  if (result.activated && state_ != State::Settings) audio_.play(Sfx::MenuSelect);
  return result;
}

MenuFrame Game::menuFrame() const {
  MenuFrame frame;
  frame.width = kLogicalW;
  frame.height = kLogicalH;
  if (isPanel(state_)) frame.style = MenuStyle::Panel;
  if (state_ == State::ConfirmNew) frame.header = screens::newGameWarning();
  if (state_ == State::ConfirmLogOut) frame.header = screens::logOutWarning();
  if (state_ == State::Colosseum) {
    frame.header = screens::colosseumLines(screens::colosseumOpen(progress_, worlds_));
  }
  if (state_ == State::Ancient) frame.header = screens::ancientLines(progress_);
  if (isOverlay(state_)) {
    frame.style = MenuStyle::Panel;
    frame.header = overlayLines();
    frame.footer = false;
  }
  return frame;
}

ThemeId Game::themeId() const {
  switch (state_) {
    // The pause menu, what opens from it and the in-level popups look the same everywhere.
    case State::Inventory:
    case State::AbilityIntro:
    case State::MapPieceReward:
    case State::LevelComplete:
    case State::Dead:
    case State::Paused:
    case State::ConfirmNew:
    case State::ConfirmLogOut:
    case State::Settings:
    case State::Controls: return ThemeId::Hub;
    case State::Map: return mapFromInventory_ ? ThemeId::Hub : ThemeId::Boat;
    case State::Shop: return ThemeId::Shop;
    case State::Colosseum: return ThemeId::Colosseum;
    case State::Ancient: return ThemeId::Shrine;
    default: return ThemeId::Plain;
  }
}

void Game::openOverlay(State overlay) {
  state_ = overlay;
  std::vector<MenuItem> items;
  if (overlay == State::Dead) {
    items = {{"Respawn", "", true}, {"Level select", "", true}};
  } else if (overlay == State::LevelComplete) {
    if (hasNextLevel()) items.push_back({"Next level", "", true});
    items.push_back({"Return to HUB", "", true});
  } else {
    items = {{"Continue", "", true}};
  }
  menu_.setItems(std::move(items));
  nav_.reset();
}

bool Game::overlayReady() const {
  switch (state_) {
    case State::Dead: return deadTime_ >= kRespawnDelay;
    case State::LevelComplete: return introTime_ >= kCompleteDelay;
    default: return introTime_ >= kIntroPanelDelay;
  }
}

void Game::updateOverlay() {
  if (!overlayReady() || !navigate(false).activated) return;  // Jump never confirms here
  switch (state_) {
    case State::Dead:
      if (menu_.selected() == 0) restartFromCheckpoint();
      else leaveLevel();
      break;
    case State::LevelComplete:
      if (!hasNextLevel() || menu_.selected() != 0 || !startLevel(worldIndex_, levelNumber_ + 1)) enterHub();
      break;
    default:
      state_ = State::Playing;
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
                                             enemies_, bosses_, currentLoadout(),
                                             progress_.levelProgress(world.id, levelNumber));
  session_ = std::move(next);
  worldIndex_ = worldIndex;
  levelNumber_ = levelNumber;
  state_ = State::Playing;
  fade_.start();
  clearHitStop();
  mapFromInventory_ = false;  // back out of level select leads to the HUB
  progress_.setLastPlayed(world.id, levelNumber);
  saveDirty_ = true;
  toastTime_ = 0.f;

  // The island's last level owes its boss's map piece until you have picked it up.
  const std::string reward = ProgressState::bossMapPiece(worlds_, worldIndex);
  if (levelNumber == world.levelCount && !reward.empty() && !progress_.ownsMapPiece(reward)) {
    session_->setMapPieceReward(reward);
    if (progress_.levelProgress(world.id, levelNumber).bossDefeated) {
      toastMessage_ = "THE MAP PIECE IS WAITING IN THE ARENA";
      toastTime_ = 4.f;
    }
  }

  camera_.setBounds(session_->level().widthPx(), session_->level().heightPx());
  const SDL_FPoint c = session_->player().renderCenter(0.f);
  camera_.snapTo(c.x, c.y);

  // Look and feel: the level's theme (per-level override, else the world's).
  backdrop_.reset();
  if (const ThemeDef* theme = themes_.find(themes_.themeFor(world.id, levelNumber))) {
    backdrop_ = std::make_unique<Backdrop>(*renderer_, *theme, kLogicalW, kLogicalH);
    session_->level().setTint(*renderer_, theme->tileTint);
  }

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
  backdrop_.reset();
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
  while (tick()) {
  }
  shutdown();
}

bool Game::tick() {
  const Uint64 now = SDL_GetPerformanceCounter();
  const Uint64 last = lastCounter_.value_or(now);
  lastCounter_ = now;
  // Clamp to avoid the "spiral of death" after a long stall (e.g. window drag).
  const double frame =
      std::min(double(now - last) / double(SDL_GetPerformanceFrequency()), 0.25);
  accumulator_ += frame;

  handleEvents();
  while (accumulator_ >= kDt) {
    update(static_cast<float>(kDt));
    input_.endTick();  // edges are consumed per update step, not per frame
    accumulator_ -= kDt;
  }

  // When gameplay is frozen (or in a menu), stop interpolating.
  float alpha = static_cast<float>(accumulator_ / kDt);
  if (state_ != State::Playing || hitStop_ > 0.f) alpha = 1.f;
  updateCamera(alpha, static_cast<float>(frame));
  render(alpha);
  return running_;
}

void Game::shutdown() {
  flush();
}

void Game::handleEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    renderer_->toLogical(e);  // mouse positions in the same space the menus are drawn in
    if (e.type == SDL_EVENT_QUIT) running_ = false;

    if (capturing_) {  // waiting for the player to press the new key
      if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        if (e.key.scancode == SDL_SCANCODE_ESCAPE) {
          finishCapture(nullptr);
        } else if (rules_.reservesBrowserKeys && platform::isBrowserKey(e.key.scancode)) {
          menuMessage_ = "The browser uses that key. Pick another.";  // still waiting
          messageTime_ = 3.f;
          audio_.play(Sfx::MenuBack);
        } else {
          const Binding b = Binding::key(e.key.scancode);
          finishCapture(&b);
        }
      } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
        finishCapture(nullptr);  // clicking cancels; the press itself activates nothing
      } else if (e.type == SDL_EVENT_KEY_UP || e.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
                 e.type == SDL_EVENT_WINDOW_HIDDEN) {
        input_.processEvent(e);  // releases must still arrive, or keys would get stuck
      } else if (e.type == SDL_EVENT_WINDOW_SHOWN) {
        accumulator_ = 0.0;
      } else if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        renderer_->refreshPresentation();
      }
      continue;
    }

    input_.processEvent(e);
    // Alt-tabbing away, minimising or switching browser tab pauses.
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WINDOW_HIDDEN) pauseIfPlaying();
    // No frames ran while hidden: don't fast-forward through the gap.
    if (e.type == SDL_EVENT_WINDOW_SHOWN) accumulator_ = 0.0;
    if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) renderer_->refreshPresentation();

    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
      if (e.key.scancode == SDL_SCANCODE_F11) {
        toggleFullscreen();
      }
    }

#ifdef PP_DEV_TOOLS
    // Developer shortcuts (raw keys on purpose; not rebindable).
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
      if (e.key.scancode == SDL_SCANCODE_F1) debugOverlay_ = !debugOverlay_;
      if (e.key.scancode == SDL_SCANCODE_F4) debugBoxes_ = !debugBoxes_;
      if (e.key.scancode == SDL_SCANCODE_F8) clock_.nextPhase();
      if (e.key.scancode == SDL_SCANCODE_F9) {  // the next missing map piece; it is saved
        for (const WorldDef& w : worlds_.worlds()) {
          if (w.mapPiece.empty() || !progress_.addMapPiece(w.mapPiece)) continue;
          saveDirty_ = true;
          if (isMenu(state_)) enterMenu(state_, menu_.selected());
          break;
        }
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
#endif
  }
}

void Game::pauseIfPlaying() {
  if (state_ == State::Playing && session_) enterMenu(State::Paused);
}

void Game::update(float dt) {
  fade_.update(dt);
  uiTime_ += dt;
  if (isAccount(state_)) {  // before the timers: a notice about the save waits for the HUB
    if (isCloud(state_)) {
      updateAudio();
      if (state_ == State::LogOut) {
        updateLogOut(dt);
      } else {
        updateSync(dt);
        if (isCloud(state_)) updateCloudPage();
      }
    } else {
      updateAccount(dt);
    }
    return;
  }
  toastTime_ = std::max(0.f, toastTime_ - dt);
  messageTime_ = std::max(0.f, messageTime_ - dt);
  updateSaving(dt);
  if (sync_) {
    updateSync(dt);
    if (isAccount(state_)) return;
  }
  updateAudio();
  if (state_ != State::Playing) clearHitStop();

  if (isMenu(state_) || isPanel(state_)) {
    updateMenu();
    return;
  }

  // The day passes while you play, on the HUB or in a level; menus and pause stop it.
  if (state_ == State::Hub || state_ == State::Playing) clock_.advance(dt);

  if (state_ == State::Hub) {
    const auto place = hub_->placeInReach();
    const Pointer& pointer = input_.pointer();
    if (pointer.pressed) hubPress_ = SDL_FPoint{pointer.pressX, pointer.pressY};
    if (pausePressed() || clickedHubButton(hubMenuButton())) {
      audio_.play(Sfx::MenuBack);
      openPause();
    } else if (place && (input_.pressed(Action::Interact) || input_.keyPressed(SDL_SCANCODE_RETURN) ||
                         clickedHubButton(hubPromptRect(hubPrompt(*place))))) {
      usePlace(*place);
    } else {
      hub_->update(input_, dt);
      // A footstep each time the walk cycle plants the other foot.
      const int frame = hub_->walker().frame();
      if (frame != lastStepFrame_ && hub_->walker().moving()) audio_.play(Sfx::Step);
      lastStepFrame_ = frame;
    }
    return;
  }

  if (pausePressed()) {
    if (state_ == State::Playing) {
      clearHitStop();
      enterMenu(State::Paused);
      return;
    }
    if (state_ == State::Dead) {
      leaveLevel();
      return;
    }
    if (state_ == State::LevelComplete) {
      enterHub();
      return;
    }
  }

  switch (state_) {
    case State::LevelComplete:
    case State::AbilityIntro:
    case State::MapPieceReward:
      introTime_ += dt;
      session_->updateEffects(dt);
      updateOverlay();
      return;
    case State::Dead:
      deadTime_ += dt;
      session_->updateEffects(dt);
      updateOverlay();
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
  for (const int id : session_->takeNewHearts()) {
    if (progress_.recordHeart(world.id, levelNumber_, id)) saveDirty_ = true;
  }
  for (const std::string& key : session_->takeNewRelics()) {
    if (progress_.addRelic(key)) saveDirty_ = true;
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
      introTime_ = 0.f;
      openOverlay(State::LevelComplete);
      saveGame();
      break;
    case LevelSession::Event::ItemFound:
      toastMessage_ = session_->itemMessage();
      toastTime_ = 3.f;
      saveGame();
      break;
    case LevelSession::Event::AbilityUnlocked:
      if (session_->lastUnlocked()) {
        progress_.abilities().unlock(session_->lastUnlocked()->id);  // permanent
        introTime_ = 0.f;
        openOverlay(State::AbilityIntro);
      }
      saveGame();
      break;
    case LevelSession::Event::PlayerDied:
      deadTime_ = 0.f;
      openOverlay(State::Dead);
      break;
    case LevelSession::Event::CheckpointReached:
      toastMessage_ = "CHECKPOINT REACHED";
      toastTime_ = 2.0f;
      saveGame();
      break;
    case LevelSession::Event::BossDefeated:
      toastMessage_ = session_->mapPiecePending() ? "BOSS DEFEATED! TAKE THE MAP PIECE" : "BOSS DEFEATED!";
      toastTime_ = 3.5f;
      progress_.markBossDefeated(world.id, levelNumber_);
      saveGame();
      break;
    case LevelSession::Event::MapPieceCollected:
      progress_.claimMapPiece(world.id, levelNumber_, session_->mapPieceId());  // permanent
      introTime_ = 0.f;
      openOverlay(State::MapPieceReward);
      toastTime_ = 0.f;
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

bool Game::extraPauseKeyFree() const {
  if (rules_.extraPauseKey == SDL_SCANCODE_UNKNOWN) return false;
  const Binding extra = Binding::key(rules_.extraPauseKey);
  for (std::size_t i = 0; i < kActionCount; ++i) {
    const auto& list = input_.bindings(static_cast<Action>(i));
    if (std::find(list.begin(), list.end(), extra) != list.end()) return false;
  }
  return true;
}

bool Game::pausePressed() const {
  return input_.pressed(Action::Pause) || input_.keyPressed(SDL_SCANCODE_ESCAPE) ||
         (extraPauseKeyFree() && input_.keyPressed(rules_.extraPauseKey));
}

std::string Game::backKey() const {
  if (!extraPauseKeyFree()) return "Esc";
  return std::string("Esc/") + SDL_GetScancodeName(rules_.extraPauseKey);
}

SDL_FRect Game::hubMenuButton() const {
  const float w = static_cast<float>((backKey() + ": menu").size() * 8);
  return {5.f, kLogicalH - 16.f, w + 6.f, 12.f};
}

bool Game::clickedHubButton(const SDL_FRect& button) const {
  const Pointer& p = input_.pointer();
  const SDL_FPoint up{p.releaseX, p.releaseY};
  // Press and release must both land on it, as for every menu row.
  return p.released && hubPress_ && SDL_PointInRectFloat(&*hubPress_, &button) &&
         SDL_PointInRectFloat(&up, &button);
}

std::string Game::hubPrompt(hub::Place place) const {
  return keyName(Action::Interact) + ": " + hub::actionText(place);
}

std::string Game::timeOfDayText() const {
  const int seconds = static_cast<int>(clock_.time());
  char text[64];
  std::snprintf(text, sizeof text, "HUB time %d:%02d/10:00 %s  F8: next", seconds / 60,
                seconds % 60, hub::phaseName(clock_.phase()));
  return text;
}

void Game::updateCamera(float alpha, float frameDt) {
  if (state_ == State::Hub) {
    camera_.follow(hub_->focus().x, hub_->focus().y, frameDt);
    camera_.updateShake(frameDt);
    return;
  }
  if (state_ == State::LevelSelect && backdrop_) backdrop_->update(frameDt);
  if (!session_) return;
  if (backdrop_ && !isPanel(state_)) backdrop_->update(frameDt);
  const SDL_FPoint c = session_->player().renderCenter(alpha);
  camera_.follow(c.x, c.y, frameDt);
  camera_.updateShake(frameDt);
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

std::string Game::overlayTitle() const {
  switch (state_) {
    case State::Dead: return "YOU DIED";
    case State::LevelComplete: return "LEVEL COMPLETE";
    case State::MapPieceReward: return "MAP PIECE FOUND!";
    case State::AbilityIntro:
      if (const AbilityInfo* info = session_->lastUnlocked()) return std::string(info->name) + " ACQUIRED!";
      break;
    default: break;
  }
  return "";
}

std::vector<std::string> Game::overlayLines() const {
  std::vector<std::string> lines;
  if (state_ == State::AbilityIntro) {
    if (const AbilityInfo* info = session_->lastUnlocked()) lines = screens::abilityDetail(input_, std::string(info->id));
  } else if (state_ == State::MapPieceReward) {
    if (const MapPieceDef* piece = items_.mapPiece(session_->mapPieceId())) {
      lines.push_back(piece->name);
      for (const std::string& line : screens::wrapText(piece->description, 56)) lines.push_back(line);
      lines.emplace_back();
    }
    lines.emplace_back("Island complete!");
    if (worldIndex_ + 1 < worlds_.worlds().size()) {
      const WorldDef& next = worlds_.worlds()[worldIndex_ + 1];
      lines.push_back(std::filesystem::exists(next.levelPath(1)) ? next.name + " is now open."
                                                                  : "Next island unlocked: coming soon.");
    }
  } else if (state_ == State::LevelComplete) {
    const WorldDef& world = worlds_.worlds()[worldIndex_];
    lines.push_back("Coins: " + std::to_string(session_->coinsFound()) + "/" +
                    std::to_string(session_->coinsTotal()));
    if (levelNumber_ == world.levelCount) {
      lines.push_back(worldIndex_ + 1 < worlds_.worlds().size() ? "World complete! Next world unlocked."
                                                                 : "World complete!");
    }
  }
  return lines;
}

void Game::drawOverlay(Renderer& r, float alpha) {
  // The found item floats up above the panda's head (world space, so it follows the camera).
  if (state_ == State::AbilityIntro || state_ == State::MapPieceReward) {
    const SDL_FPoint c = session_->player().renderCenter(alpha);
    const float rise = std::min(introTime_ / kIntroRiseTime, 1.f);
    const SDL_FPoint at{c.x, c.y - 30.f - rise * 22.f};
    if (state_ == State::MapPieceReward) drawMapPieceIcon(r, camera_, at, introTime_);
    else if (const AbilityInfo* info = session_->lastUnlocked()) drawAbilityIcon(r, camera_, info->id, at, introTime_);
  }
  if (state_ == State::Dead) {
    const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
    const float fade = std::min(deadTime_ / kDeathFadeTime, 1.f);
    r.fillRect({0.f, 0.f, static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)},
               {25, 10, 10, static_cast<Uint8>(fade * 150.f)}, screen);
  }
  // Level complete shows at once; the others wait for their animation.
  if (state_ != State::LevelComplete && !overlayReady()) return;
  MenuLook look;
  look.pressed = nav_.pressed();
  look.theme = &uiThemes_->get(themeId());
  look.wash = false; // the level stays in view behind the popup
  drawMenu(r, menuFrame(), overlayTitle(), menu_, "", look);
}

void Game::drawPreview(Renderer& r, const SDL_FRect& box, const std::string& fur) {
    const CosmeticDef* c = items_.cosmetic(fur);
    screens::drawPandaPreview(r, pandaSheet_, box, c ? c->tint : SDL_Color{255, 255, 255, 255});
    applyCosmetic(); // back to what is actually equipped
}

void Game::renderMenu(Renderer& r) {
  std::string title, footer;
  switch (state_) {
    case State::Map:
      footer = session_ ? "View only during a level.  " + backKey() + ": back"
                        : "Arrows or mouse: choose  Enter: sail  " + backKey() + ": back";
      break;
    case State::LevelSelect:
      footer = "Arrows or mouse: choose   Enter or click: play   " + backKey() + ": back";
      break;
    case State::Settings:
      title = "SETTINGS";
      footer = "Left/Right or click < >: change   " + backKey() + ": back";
      break;
    case State::Controls:
      title = "CONTROLS";
      footer = capturing_ ? std::string("Press a key...   Esc or click: cancel")
                          : "Enter or click: rebind   " + backKey() + ": back";
      break;
    case State::Inventory:
      footer = "Left/Right: tab   Enter or click: equip   " + backKey() + ": back";
      if (const auto entries = screens::inventoryEntries(invTab_, inventoryData());
          menu_.selected() < static_cast<int>(entries.size()) &&
          entries[static_cast<std::size_t>(menu_.selected())].id == screens::kAdventureMapId) {
        footer = "Left/Right: tab   Enter or click: open   " + backKey() + ": back";
      }
      break;
    case State::Shop:
        footer = "Left/Right: tab   Enter: buy   " + backKey() + ": back";
        break;
    default:
      break;
  }
  if (progress_.debugUnlockAll) footer += "  [UNLOCK-ALL]";
  if (messageTime_ > 0.f) footer = menuMessage_;
  if (state_ == State::Inventory) {
    const screens::InventoryData data = inventoryData();
    screens::InventoryLook inv{nav_.pressed(),
                               screens::fitDetailBox(screens::inventoryDetail(invTab_, menu_.selected(), data, input_)),
                               footer, &uiThemes_->get(themeId())};
    screens::drawInventory(r, invTab_, data, menu_, inv);
    // The panda, wearing the highlighted fur if you're browsing skins.
    const auto entries = screens::inventoryEntries(invTab_, data);
    const int row = menu_.selected();
    if (row < static_cast<int>(entries.size()) &&
        entries[static_cast<std::size_t>(row)].id == screens::kAdventureMapId) {
        constexpr float kSmall = 0.32f;
        const SDL_FRect& box = screens::kInventoryPreview;
        const SDL_FPoint at{box.x + (box.w - screens::kMapCellW * 3.f * kSmall) * 0.5f,
                            box.y + (box.h - screens::kMapCellH * 3.f * kSmall) * 0.5f};
        const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
        r.fillRect({box.x + 4.f, at.y - 4.f, box.w - 8.f, screens::kMapCellH * 3.f * kSmall + 8.f},
                   {66, 48, 36, 255}, screen);
        screens::drawWorldMap(r, *mapArt_, worlds_, progress_, at, kSmall);
        return;
    }
    std::string fur = progress_.equippedCosmetic();
    if (invTab_ == screens::InvTab::Skins && row < static_cast<int>(entries.size())) {
        fur = entries[static_cast<std::size_t>(row)].id;
    }
    drawPreview(r, screens::kInventoryPreview, fur);
    return;
  }
  if (state_ == State::Shop) {
      const screens::ShopLook shop{nav_.pressed(), footer, uiThemes_->get(ThemeId::Shop), uiTime_};
      screens::drawShop(r, shopSection_, progress_, items_, menu_, shop);
      if (shopSection_ == screens::ShopSection::Skins) {
          const auto entries = screens::shopEntries(shopSection_, progress_, items_);
          const int row = menu_.selected();
          const std::string fur = row < static_cast<int>(entries.size())
                                      ? entries[static_cast<std::size_t>(row)].id
                                      : progress_.equippedCosmetic();
          drawPreview(r, screens::kShopPreview, fur);
      }
      return;
  }
  if (state_ == State::Map) {
    screens::drawMap(r, *mapArt_, worlds_, progress_, menu_,
                     {nav_.pressed(), footer, uiThemes_->get(themeId()),
                      mapFromInventory_ ? "Return to the inventory" : "Return to the HUB",
                      mapReveal_});
    return;
  }
  if (state_ == State::LevelSelect) {
    const WorldDef& world = worlds_.worlds()[worldIndex_];
    screens::LevelSelectLook cards{nav_.pressed(), footer};
    if (const ThemeDef* t = themes_.find(themes_.themeFor(world.id, 1))) cards.accent = t->accent;
    cards.art = levelArt_.get();
    if (backdrop_) {
      const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
      backdrop_->renderBack(r, screen, static_cast<float>(kLogicalH));
      backdrop_->renderFront(r, screen, static_cast<float>(kLogicalH));
    }
    screens::drawLevelSelect(r, world, progress_, menu_, cards);
    return;
  }
  MenuLook look;
  look.pressed = nav_.pressed();
  look.theme = &uiThemes_->get(themeId());
  drawMenu(r, menuFrame(), title, menu_, footer, look);
}

void Game::renderCounters(Renderer& r) {
  drawCounters(r, progress_.coins(), static_cast<int>(progress_.relics().size()), kLogicalW);
}

void Game::renderPanel(Renderer& r) {
  std::string title = "PAUSED";
  std::string footer = backKey() + (session_ ? ": resume" : ": continue");
  if (state_ == State::ConfirmNew) {
    title = "NEW GAME?";
    footer = backKey() + ": cancel";
  } else if (state_ == State::ConfirmLogOut) {
    title = "LOG OUT?";
    footer = backKey() + ": cancel";
  } else if (state_ == State::Colosseum || state_ == State::Ancient) {
    title = state_ == State::Colosseum ? screens::kColosseumTitle : screens::kAncientShrineTitle;
    footer = "Enter, click or " + backKey() + ": leave";
  }
  MenuLook look;
  look.pressed = nav_.pressed();
  look.theme = &uiThemes_->get(themeId());
  drawMenu(r, menuFrame(), title, menu_, footer, look);
}

void Game::render(float alpha) {
  Renderer& r = *renderer_;
  r.beginFrame({235, 225, 200, 255});  // paper-ish background

  if (isAccount(state_)) {
    renderAccount(r);
    return;
  }

  if (!isMenu(state_) && !session_) {  // on the HUB, perhaps with a small menu over it
    hub_->render(r, camera_, hubSheet_, clock_.lighting());
    if (debugOverlay_) r.drawLabel(6.f, 6.f, timeOfDayText());
    if (state_ == State::Hub) {
      const SDL_FRect menuAt = hubMenuButton();
      r.drawLabel(menuAt.x + 3.f, menuAt.y + 2.f, backKey() + ": menu");
      if (const auto place = hub_->placeInReach()) {
        const std::string prompt = hubPrompt(*place);
        const SDL_FRect at = hubPromptRect(prompt);
        r.drawLabel(at.x + 3.f, at.y + 2.f, prompt);
      }
    }
    if (toastTime_ > 0.f) {
      r.drawLabel((static_cast<float>(kLogicalW) - static_cast<float>(toastMessage_.size() * 8)) * 0.5f,
                  14.f, toastMessage_);
    }
    if (isPanel(state_)) renderPanel(r);
    finishFrame(r);
    return;
  }

  if (isMenu(state_)) {
    renderMenu(r);
    finishFrame(r);
    return;
  }

  const float levelH = session_->level().heightPx();
  if (backdrop_) backdrop_->renderBack(r, camera_, levelH);
  session_->render(r, camera_, pandaSheet_, alpha, debugBoxes_);
  if (backdrop_) backdrop_->renderFront(r, camera_, levelH);

  const Player& player = session_->player();
  drawHud(r, player, kLogicalW, kLogicalH);
  if (toastTime_ > 0.f) {
    r.drawLabel((static_cast<float>(kLogicalW) - static_cast<float>(toastMessage_.size() * 8)) * 0.5f,
                14.f, toastMessage_);
  }
  if (const std::string* hint = session_->activeHint()) {
    drawHint(r, expandHintText(*hint, [this](std::string_view id) -> std::optional<std::string> {
               for (std::size_t i = 0; i < kActionCount; ++i) {
                 if (id == kActionIds[i]) return screens::bindingList(input_.bindings(static_cast<Action>(i)));
               }
               return std::nullopt;
             }),
             kLogicalW, kLogicalH);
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
    r.drawLabel(6.f, kTop, line);
    std::snprintf(line, sizeof line, "dbl:%s sword:%s boom:%s%s swing:%d",
                  player.abilities().doubleJump ? "ON" : "OFF",
                  player.abilities().sword ? "ON" : "OFF",
                  player.abilities().boomerang ? "ON" : "OFF",
                  player.boomerangInFlight() ? "(flying)" : "", player.attackStep());
    r.drawLabel(6.f, kTop + 12.f, line);
    r.drawLabel(6.f, kTop + 24.f, "F1 overlay F2 dbl F3 sword F4 boxes F5 heal F6 boom F9 piece");
    r.drawLabel(6.f, kTop + 48.f, timeOfDayText());
    std::snprintf(line, sizeof line, "%s  L%02d  coins here: %d/%d",
                  worlds_.worlds()[worldIndex_].name.c_str(), levelNumber_, session_->coinsFound(),
                  session_->coinsTotal());
    r.drawLabel(6.f, kTop + 36.f, line);
  }

  if (isOverlay(state_)) drawOverlay(r, alpha);
  if (isPanel(state_)) renderPanel(r);
  finishFrame(r);
}

void Game::updateAccount(float dt) {
  updateAudio();
  if (!account_->update(dt, renderer_->presentationArea())) {
    switch (account_->form()) {
      case account::Form::Login: state_ = State::Login; break;
      case account::Form::Register: state_ = State::Register; break;
      default: state_ = State::SessionCheck; break;
    }
    return;
  }
  const std::string name = account_->username();
  const std::string accountId = account_->accountId();
  const bool created = account_->created();
  if (!sync_->begin(accountId)) {
    leaveSession("Something went wrong. Please try again");
    return;
  }
  account_.reset();
  save_ = SaveFile{sync_->cachePath(), &storage_};
  if (created) {
    std::error_code ignored;
    std::filesystem::create_directories(importMarker().parent_path(), ignored);
    std::ofstream{importMarker()} << "1";
    storage_.commit();
  }
  showCloudPage(State::CloudLoad);
  if (toastTime_ <= 0.f) {
    toastMessage_ = "Welcome, " + name + "!";
    toastTime_ = 4.f;
  }
}

void Game::renderAccount(Renderer& r) {
  if (isCloud(state_)) {
    screens::renderCloudPage(r, registerPage_, cloudPage_, menu_.selected());
    r.endFrame();
    return;
  }
  // The pages without fields use the single blank card of the create-account art.
  account_->render(r, account_->form() == account::Form::Login ? loginPage_ : registerPage_);
  r.endFrame();  // no coin counters: nobody is playing yet
}

void Game::finishFrame(Renderer& r) {
  renderCounters(r);  // after everything, so no overlay covers them
  if (fade_.active()) {
    const Camera screen{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
    r.fillRect({0.f, 0.f, static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)},
               {25, 18, 20, static_cast<Uint8>(fade_.cover() * 255.f)}, screen);
  }
  r.endFrame();
}

}  // namespace pp