#pragma once
#include "account/CloudSync.hpp"
#include "ui/screens/CloudPage.hpp"
#include "account/AccountService.hpp"
#include "audio/AudioManager.hpp"
#include "core/Camera.hpp"
#include "core/SdlDeleters.hpp"
#include "gameplay/Boss.hpp"
#include "gameplay/EnemyDef.hpp"
#include "gameplay/Loadout.hpp"
#include "gameplay/PlayerData.hpp"
#include "hub/HubSession.hpp"
#include "input/InputManager.hpp"
#include "platform/Platform.hpp"
#include "progress/Items.hpp"
#include "progress/ProgressState.hpp"
#include "render/Backdrop.hpp"
#include "render/Renderer.hpp"
#include "render/Theme.hpp"
#include "save/SaveFile.hpp"
#include "settings/Settings.hpp"
#include "ui/Menu.hpp"
#include "ui/Navigator.hpp"
#include "ui/Transition.hpp"
#include "ui/screens/AccountScreen.hpp"
#include "ui/screens/InventoryScreen.hpp"
#include "ui/screens/LevelSelectScreen.hpp"
#include "ui/screens/MapScreen.hpp"
#include "ui/screens/PauseScreen.hpp"
#include "ui/screens/ShopScreen.hpp"
#include "world/LevelSession.hpp"
#include "world/WorldDatabase.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace pp {

class Game {
  public:
    static constexpr int kLogicalW = 640;
    static constexpr int kLogicalH = 360;
    static constexpr double kDt = 1.0 / 60.0; // fixed update step (seconds)

    // `savePath` empty: the per-user save file. Tests pass their own so it is never touched.
    // `rules`: this build's, unless a test asks for another platform's.
    // `storage`: where saves are kept, this build's if null. It must outlive the game.
    // `page`: fullscreen when the page owns the window, this build's if null. Same lifetime.
    // `accounts`: this build's if null; with one that is available, the game opens by checking
    // the session, and shows the login screen if there is none. Same lifetime.
    explicit Game(std::filesystem::path savePath = {}, platform::Rules rules = platform::rules(),
                  SaveStorage* storage = nullptr, platform::PageScreen* page = nullptr,
                  account::AccountService* accounts = nullptr);
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Runs frames until the player quits, then saves. Blocks, so desktop only.
    void run();
    // One frame: input, however many fixed updates are due, then drawing. False once the player
    // has quit. The browser build calls this once per animation frame.
    bool tick();
    // Writes anything unsaved now.
    void flush();
    // Call after the last tick().
    void shutdown();

  private:
    friend struct GameTestAccess; // tests/system drives the real screens through this

    enum class State {
        // Full-screen menus (no level needed). Keep these first: isMenu() relies on the order.
        Map,
        LevelSelect,
        Settings,
        Controls,
        Inventory,
        Shop,
        // Walking the HUB town
        Hub,
        // In a level
        Playing,
        // Small menus over the HUB or a level
        Paused,
        ConfirmNew,
        Colosseum,
        Ancient,
        // Level overlays
        AbilityIntro,
        MapPieceReward,
        LevelComplete,
        Dead,
        // Before the game: no save is applied and no world is shown or running
        SessionCheck, // also while the server can't be reached, or another tab has the game
        Login,
        Register,
        // Signed in, but the save is in question. No world runs.
        CloudLoad,    // fetching it, or unable to
        SaveConflict, // this device and the account have both moved on; also during play
        ImportSave,   // a new account, and this browser holds an anonymous save
        LogOut,       // sending the last changes, then ending the session
        ConfirmLogOut // a small menu like ConfirmNew
    };
    static bool isCloud(State s) {
        return s == State::CloudLoad || s == State::SaveConflict || s == State::ImportSave ||
               s == State::LogOut;
    }
    static bool isAccount(State s) {
        return s == State::SessionCheck || s == State::Login || s == State::Register || isCloud(s);
    }
    // Level screens that show buttons over the game.
    static bool isOverlay(State s) {
        return s == State::AbilityIntro || s == State::MapPieceReward || s == State::LevelComplete ||
               s == State::Dead;
    }
    // Small menus drawn over the world.
    static bool isPanel(State s) {
        return s == State::Paused || s == State::ConfirmNew || s == State::ConfirmLogOut || s == State::Colosseum || s == State::Ancient;
    }
    static bool isMenu(State s) {
        return static_cast<int>(s) <= static_cast<int>(State::Shop);
    }

    void handleEvents();
    void pauseIfPlaying(); // the player looked away
    bool extraPauseKeyFree() const; // there is one, and no action is bound to it
    bool pausePressed() const;      // Escape, the Pause binding or the extra key
    std::string backKey() const;    // how the footers name it
    SDL_FRect hubMenuButton() const;
    void update(float dt); // fixed step
    void updateMenu();
    void updateCamera(float alpha, float frameDt); // once per rendered frame
    void render(float alpha);
    void renderMenu(Renderer& r);
    void renderPanel(Renderer& r); // the pause menu, a confirmation or a HUB place
    void usePlace(hub::Place place);
    void renderCounters(Renderer& r);
    void finishFrame(Renderer& r); // counters, the fade, then present
    bool clickedHubButton(const SDL_FRect& button) const;
    std::string hubPrompt(hub::Place place) const;
    std::string timeOfDayText() const; // for the developer overlay
    void drawOverlay(Renderer& r, float alpha);

    // Navigation shared by menus and overlays.
    NavKeys navKeys(bool jumpConfirms) const;
    NavResult navigate(bool jumpConfirms);
    MenuFrame menuFrame() const;
    ThemeId themeId() const; // the look of the menu on screen
    void openOverlay(State overlay);
    bool overlayReady() const; // false while its opening animation still ignores input
    void updateOverlay();
    std::string overlayTitle() const;
    std::vector<std::string> overlayLines() const;

    // Loads the save, applies it and enters the HUB: at once without accounts, and only after
    // signing in with them.
    void startPlaying();
    void enterGame(const SaveData& data, const std::string& notice);
    void updateSync(float dt);
    void showCloudPage(State state);
    void updateCloudPage();
    void leaveSession(const std::string& notice);
    // Logging out: flush, then ask the server, then forget everything.
    enum class LogOutStep { Saving, NotSaved, Asking, Failed };
    void startLogOut();
    void showLogOutStep(LogOutStep step);
    void updateLogOut(float dt);
    void stayLoggedIn();
    LogOutStep logOutStep_ = LogOutStep::Saving;
    bool hasProgress(const ProgressState& progress) const;
    void applySave(const SaveData& data);
    void enterHub();

    void updateAccount(float dt);
    void renderAccount(Renderer& r);

    // Menus
    void enterMenu(State menuState, int selected = 0);
    void openPause(screens::PauseAction focus = screens::PauseAction::Resume);
    void resume(); // close the pause menu
    void activatePause(screens::PauseAction action);
    void startNewGame();
    bool saveGame(); // false (and a toast) on failure
    void updateSaving(float dt); // autosave, and failures reported late
    void showSaveFailure();
    void applySettings();
    void applyAudioSettings();
    void updateAudio();
    void captureWindowSettings();
    void toggleFullscreen();             // F11
    Settings shownSettings() const;      // what the settings menu displays
    void adjustSetting(int index, int dir, bool confirm);
    void leaveSettings();
    void leaveControls();
    void leaveInventory();
    void openShopSection(screens::ShopSection section);
    void buyItem(int row);
    // The panda in a preview box, wearing the skin `fur` ("" = default).
    void drawPreview(Renderer& r, const SDL_FRect& box, const std::string& fur);
    void openInventoryTab(screens::InvTab tab);
    void openMapFromInventory();
    void leaveMap(); // back to wherever it was opened from
    void rememberMapPieces(); // none of the pieces held now needs its arrival shown
    void equipFromInventory(int row);
    screens::InventoryData inventoryData() const;
    void applyCosmetic();
    Loadout currentLoadout() const;
    std::string keyName(Action a) const;
    void finishCapture(const Binding* binding); // nullptr = cancelled
    void rebind(Action action, const Binding& binding);
    void restartFromCheckpoint();
    void clearHitStop();
    int firstOpenLevel(std::size_t worldIndex) const; // 0-based index for the level menu

    // Levels
    void loadLevel(std::size_t worldIndex, int levelNumber);  // throws on a bad map
    bool startLevel(std::size_t worldIndex, int levelNumber); // false + message on failure
    void leaveLevel();                                        // back to level select (after dying)
    // (the pause menu's "Return to HUB" uses enterHub)
    bool hasNextLevel() const;

    const platform::Rules rules_;

    // Member order matters (destroyed in reverse): the session (bodies, level
    // textures) goes first, then the data it references, then textures, then the
    // renderer, then the window.
    std::unique_ptr<SDL_Window, SdlDeleter> window_;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<UiThemes> uiThemes_; // menu looks; textures, so after the renderer
    SpriteSheet pandaSheet_;
    SpriteSheet hubSheet_; // the panda seen from the front, back and side
    WorldDatabase worlds_;
    PlayerData playerData_;
    EnemyDatabase enemies_;
    BossDatabase bosses_;
    ItemDatabase items_;
    std::string toastMessage_;
    ProgressState progress_;
    SaveStorage& storage_;
    platform::PageScreen& page_;
    bool shownFullscreen_ = false; // as the settings menu last drew it
    account::AccountService& accounts_;
    std::unique_ptr<screens::AccountScreen> account_; // null once signed in, or without accounts
    Texture loginPage_, registerPage_;                // after the renderer, like all textures
    SaveFile save_;
    std::unique_ptr<account::CloudSync> sync_; // only with accounts
    screens::CloudPage cloudPage_;
    std::optional<SaveData> fresh_; // the new account's empty save, while importing is offered
    // Left in a new account's folder until the import question is answered.
    std::filesystem::path importMarker() const {
        return sync_->cachePath().parent_path() / "import-pending";
    }
    void clearImportMarker();
    bool offlineTold_ = false;
    std::filesystem::path anonymousSave_;
    bool playing_ = false; // the save has been loaded; until then nothing may be written
    Settings settings_;
    bool saveDirty_ = false; // something changed since the last write
    float unsavedTime_ = 0.f; // how long it has been waiting
    AudioManager audio_;
    bool musicDucked_ = false;
    float hitStop_ = 0.f; // remaining impact freeze (seconds)
    ThemeDatabase themes_;
    std::unique_ptr<hub::HubSession> hub_;  // kept, so you return to where you stood
    hub::TimeOfDay clock_;                  // only the HUB is lit by it; not saved
    std::unique_ptr<LevelSession> session_; // null while in the menus
    std::unique_ptr<Backdrop> backdrop_;    // null in menus and when no theme applies

    InputManager input_;
    Camera camera_{static_cast<float>(kLogicalW), static_cast<float>(kLogicalH)};
    MenuList menu_;
    screens::InvTab invTab_ = screens::InvTab::Melee;
    screens::ShopSection shopSection_ = screens::ShopSection::Skins;
    std::unique_ptr<screens::MapArt> mapArt_; // textures, so destroyed before the renderer
    std::unique_ptr<screens::LevelSelectArt> levelArt_; // the island being browsed; textures too
    bool mapFromInventory_ = false;           // otherwise it was opened at the boat
    std::set<std::string> mapPiecesSeen_;     // already shown on the map; not saved
    screens::MapReveal mapReveal_;            // pieces sliding into place
    float uiTime_ = 0.f; // for animated menu icons
    Navigator nav_;
    Transition fade_;
    int lastStepFrame_ = 0; // the HUB walk frame last heard
    std::optional<SDL_FPoint> hubPress_; // where the left button last went down on the HUB
    std::string menuMessage_;
    State state_ = State::Hub;
    bool capturing_ = false;                 // waiting for a key to bind
    Action captureAction_ = Action::Jump;
    std::size_t worldIndex_ = 0;
    int levelNumber_ = 1;
    float introTime_ = 0.f;
    float deadTime_ = 0.f;
    float toastTime_ = 0.f;   // "checkpoint reached" message timer
    float messageTime_ = 0.f; // menu error message timer
    bool running_ = true;
    std::optional<Uint64> lastCounter_; // when the previous tick() ran
    double accumulator_ = 0.0;          // time not yet simulated (seconds)
    bool debugOverlay_ = false; // F1 in Debug builds
    bool debugBoxes_ = false;
};

} // namespace pp