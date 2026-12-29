#pragma once
// Drives the real Game through the same SDL events a mouse and keyboard send.
#include "core/Game.hpp"

#include "Screenshot.hpp"
#include "TestSupport.hpp"
#include "ui/screens/LevelSelectScreen.hpp"
#include "ui/screens/MapScreen.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>

namespace pp {

struct GameTestAccess {
    using State = Game::State;

    explicit GameTestAccess(const std::filesystem::path& save,
                            platform::Rules rules = platform::desktopRules(),
                            SaveStorage* storage = nullptr,
                            platform::PageScreen* page = nullptr,
                            account::AccountService* accounts = nullptr) {
        std::filesystem::current_path(test::assetPath("").parent_path().parent_path());
        game = std::make_unique<Game>(save, rules, storage, page, accounts);
        tick(); // swallow the window's start-up events
    }

    // The game starts on the HUB; the menu tests begin from the menu it opens.
    void openMenu() {
        key(SDL_SCANCODE_ESCAPE);
    }

    void tick(int n = 1) {
        for (int i = 0; i < n; ++i) {
            game->handleEvents();
            game->update(static_cast<float>(Game::kDt));
            game->input_.endTick();
        }
    }
    State state() const { return game->state_; }
    int selected() const { return game->menu_.selected(); }
    std::string label() const { return game->menu_.items()[static_cast<std::size_t>(selected())].label; }

    int row(const std::string& wanted) const {
        const auto& items = game->menu_.items();
        for (std::size_t i = 0; i < items.size(); ++i)
            if (items[i].label == wanted) return static_cast<int>(i);
        ADD_FAILURE() << "no row called " << wanted;
        return 0;
    }
    // Logical (640x360) centre of a row.
    SDL_FPoint at(const std::string& wanted) const {
        if (state() == State::Map) {
            const SDL_FRect a = screens::mapHitRects(game->worlds_)[static_cast<std::size_t>(row(wanted))];
            return {a.x + a.w * 0.5f, a.y + a.h * 0.5f};
        }
        if (state() == State::Inventory || state() == State::Shop) {
            const int entries = row("Back"); // the entries come first, the tabs after Back
            const int tabs = static_cast<int>(game->menu_.items().size()) - entries - 1;
            const auto areas = state() == State::Shop
                                   ? screens::shopHitRects(entries, selected())
                                   : screens::inventoryHitRects(entries, selected(), tabs);
            const SDL_FRect a = areas[static_cast<std::size_t>(row(wanted))];
            return {a.x + a.w * 0.5f, a.y + a.h * 0.5f};
        }
        if (state() == State::LevelSelect) {
            const int count = static_cast<int>(game->menu_.items().size()) - 1;
            const SDL_FRect a = screens::levelHitRects(count)[static_cast<std::size_t>(row(wanted))];
            return {a.x + a.w * 0.5f, a.y + a.h * 0.5f};
        }
        const SDL_FRect r = layoutMenu(game->menu_, game->menuFrame()).rowRect(row(wanted));
        return {r.x + 30.f, r.y + r.h * 0.5f};
    }

    // Logical -> window coordinates, following the letterbox.
    SDL_FPoint toWindow(SDL_FPoint p) const {
        int w = 0, h = 0;
        SDL_GetWindowSize(game->window_.get(), &w, &h);
        float scale = std::min(w / 640.f, h / 360.f);
        if (game->settings_.integerScaling) scale = std::floor(scale);
        return {p.x * scale + (w - 640.f * scale) * 0.5f, p.y * scale + (h - 360.f * scale) * 0.5f};
    }
    void resize(int w, int h) {
        SDL_SetWindowSize(game->window_.get(), w, h);
        SDL_SyncWindow(game->window_.get());
        tick(2);
    }
    void move(SDL_FPoint logical) {
        const SDL_FPoint p = toWindow(logical);
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.windowID = SDL_GetWindowID(game->window_.get());
        e.motion.x = p.x;
        e.motion.y = p.y;
        SDL_PushEvent(&e);
        tick();
    }
    void button(SDL_FPoint logical, bool down, Uint8 which = SDL_BUTTON_LEFT) {
        const SDL_FPoint p = toWindow(logical);
        SDL_Event e{};
        e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.windowID = SDL_GetWindowID(game->window_.get());
        e.button.button = which;
        e.button.down = down;
        e.button.x = p.x;
        e.button.y = p.y;
        SDL_PushEvent(&e);
        tick();
    }
    void click(SDL_FPoint p) {
        button(p, true);
        button(p, false);
    }
    void click(const char* wanted) {
        move(at(wanted));
        click(at(wanted));
    }
    void key(SDL_Scancode sc) {
        for (const bool down : {true, false}) {
            SDL_Event e{};
            e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            e.key.windowID = SDL_GetWindowID(game->window_.get());
            e.key.scancode = sc;
            e.key.down = down;
            SDL_PushEvent(&e);
            tick();
        }
    }

    SDL_FPoint hubFeet() const {
        return game->hub_->walker().feet();
    }
    SDL_FRect landmark(const char* place) const {
        const auto area = game->hub_->landmark(place);
        EXPECT_TRUE(area) << place;
        return area.value_or(SDL_FRect{});
    }
    void standAt(SDL_FPoint feet) {
        game->hub_->walker().teleport(feet);
    }
    // Stands the panda against a landmark's southern side.
    void standAt(const char* place) {
        const SDL_FRect a = landmark(place);
        standAt({a.x + a.w * 0.5f, a.y + a.h + hub::TopDownWalker::kDepth});
    }
    void visit(const char* place) {
        standAt(place);
        key(SDL_SCANCODE_E);
    }
    void hold(SDL_Scancode sc, int ticks) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.windowID = SDL_GetWindowID(game->window_.get());
        e.key.scancode = sc;
        e.key.down = true;
        SDL_PushEvent(&e);
        tick(ticks);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        tick();
    }

    // --- shortcuts into level screens ---
    // Some exits stay shut until the level's enemies are gone.
    void defeatEnemies() {
        std::uint32_t attack = 1000;
        for (Enemy& e : game->session_->enemies()) e.takeHit({10000, {0.f, 0.f}, ++attack});
        tick(3);
    }
    // Puts the panda on the open exit, or on the waiting map piece.
    void reachExit() {
        const auto exit = game->session_->level().exitRect();
        ASSERT_TRUE(exit);
        game->session_->player().teleportToFeet({exit->x + exit->w * 0.5f, exit->y + exit->h});
        tick(3);
    }
    void takeMapPiece() {
        tick(120); // it has to drop and settle first
        const auto at = game->session_->mapPiecePosition();
        ASSERT_TRUE(at);
        game->session_->player().teleportToFeet(*at);
        tick(3);
    }
    float revealProgress() const { return game->mapReveal_.progress; }
    std::size_t revealing() const { return game->mapReveal_.islands.size(); }
    bool hasBackdrop() const { return game->backdrop_ != nullptr; }
    int levelNumber() const { return game->levelNumber_; }
    std::string levelFur() const { return game->progress_.equippedCosmetic(); }
    void startFirstLevel() {
        ASSERT_TRUE(game->startLevel(0, 1));
        tick(5);
    }
    void die() {
        game->deadTime_ = 0.f;
        game->openOverlay(State::Dead);
    }
    void finish() {
        game->introTime_ = 0.f;
        game->openOverlay(State::LevelComplete);
    }
    void skipAnimation() { tick(60); }
    float masterVolume() const { return game->settings_.masterVolume; }
    bool vsync() const { return game->settings_.vsync; }
    bool capturing() const { return game->capturing_; }
    bool running() const { return game->running_; }
    const std::vector<MenuItem>& rows() const { return game->menu_.items(); }
    bool inLevel() const { return game->session_ != nullptr; }
    ProgressState& progress() { return game->progress_; }
    Settings& settings() { return game->settings_; }
    InputManager& input() { return game->input_; }
    void save() { game->saveGame(); }
    void flush() { game->flush(); }
    bool unsaved() const { return game->saveDirty_; }
    void markUnsaved() { game->saveDirty_ = true; }
    std::string toast() const { return game->toastTime_ > 0.f ? game->toastMessage_ : ""; }

    // --- focus, visibility and platform rules ---
    void windowEvent(Uint32 type) {
        SDL_Event e{};
        e.type = type;
        e.window.windowID = SDL_GetWindowID(game->window_.get());
        SDL_PushEvent(&e);
        tick();
    }
    void press(SDL_Scancode sc, bool down) { // a key that stays where it is put
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.windowID = SDL_GetWindowID(game->window_.get());
        e.key.scancode = sc;
        e.key.down = down;
        SDL_PushEvent(&e);
        tick();
    }
    // Events only, as a real frame handles them before any update.
    void setBacklog(double seconds) { game->accumulator_ = seconds; }
    double backlog() const { return game->accumulator_; }
    void handleEventsOnly() { game->handleEvents(); }
    SDL_WindowFlags windowFlags() const { return SDL_GetWindowFlags(game->window_.get()); }
    SDL_Point windowSize() const {
        SDL_Point p{};
        SDL_GetWindowSize(game->window_.get(), &p.x, &p.y);
        return p;
    }
    SDL_RendererLogicalPresentation presentation() const { return game->renderer_->presentation(); }
    std::string message() const { return game->menuMessage_; }

    // --- window, fade and HUB buttons ---
    bool fading() const { return game->fade_.active(); }
    SDL_Point minimumWindow() const {
        SDL_Point p{};
        SDL_GetWindowMinimumSize(game->window_.get(), &p.x, &p.y);
        return p;
    }
    void useIntegerScaling(bool on) {
        game->settings_.integerScaling = on;
        game->renderer_->setIntegerScaling(on);
        tick();
    }
    // The middle of the HUB's two clickable labels.
    static SDL_FPoint hubMenuButton() { return {40.f, 350.f}; }
    static SDL_FPoint hubPrompt() { return {320.f, 330.f}; }
    void render() {
        game->updateCamera(1.f, static_cast<float>(Game::kDt));
        game->render(1.f);
    }

    // --- visual review and developer tools ---
    void screenshot(const std::filesystem::path& path) {
        for (int i = 0; i < 120; ++i) // let the camera catch up with a teleported panda
            game->updateCamera(1.f, static_cast<float>(Game::kDt));
        test::saveScreenshot(game->window_.get(), Game::kLogicalW, Game::kLogicalH,
                             [this] { render(); }, path);
    }
    bool debugOverlay() const { return game->debugOverlay_; }
    const SpriteSheet& panda() const {
        return game->pandaSheet_;
    }
    bool hasRow(const std::string& wanted) const {
        const auto& items = game->menu_.items();
        return std::any_of(items.begin(), items.end(),
                           [&](const MenuItem& i) { return i.label == wanted; });
    }
    ThemeId theme() const {
        return game->themeId();
    }
    const UiTheme& themeArt(ThemeId id) const {
        return game->uiThemes_->get(id);
    }
    hub::TimeOfDay& clock() {
        return game->clock_;
    }
    // The current frame as it stands, without moving the camera or any scenery.
    void frame(const std::filesystem::path& path) {
        test::saveScreenshot(game->window_.get(), Game::kLogicalW, Game::kLogicalH,
                             [this] { game->render(1.f); }, path);
    }
    // The whole HUB map in one image, however much of it the game's camera shows.
    void screenshotHubMap(const std::filesystem::path& path) {
        const int w = static_cast<int>(game->hub_->widthPx());
        const int h = static_cast<int>(game->hub_->heightPx());
        test::saveScreenshot(game->window_.get(), w, h, [&] {
            const Camera whole{static_cast<float>(w), static_cast<float>(h)};
            game->renderer_->beginFrame({0, 0, 0, 255});
            game->hub_->render(*game->renderer_, whole, game->hubSheet_, game->clock_.lighting());
        }, path);
    }

    std::unique_ptr<Game> game;
};

} // namespace pp
