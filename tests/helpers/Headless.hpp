#pragma once
// Headless SDL harness for integration/system tests.
//
// SDL3's "dummy" video driver (selected via SDL_VIDEODRIVER in the CTest environment) gives
// us a real SDL_Window and a software SDL_Renderer without a display. The game's own
// Renderer/Level/LevelSession code then runs unmodified, so these tests exercise the real
// system boundary rather than a mock of it.
#include "gameplay/PlayerData.hpp"
#include "input/InputManager.hpp"
#include "render/Renderer.hpp"

#include <SDL3/SDL.h>
#include <gtest/gtest.h>

#include <memory>

namespace pp::test {

constexpr float kDt = 1.f / 60.f;  // the game's fixed update step (Game::kDt)

// Fixture base: one SDL window + Renderer per test suite (cheap enough, and keeps SDL
// init/quit out of every test). Objects owning textures or physics must be members of the
// derived fixture (destroyed at the end of each test, before TearDownTestSuite).
class HeadlessTest : public ::testing::Test {
  public:
    static void SetUpTestSuite();
    static void TearDownTestSuite();

  protected:
    static Renderer& renderer() { return *renderer_; }

  private:
    static SDL_Window* window_;
    static Renderer* renderer_;
};

// Deterministic keyboard: presses/releases are real SDL events fed to a real InputManager.
// tick() mirrors the game loop (the system under test sees edges for exactly one update).
class ScriptedInput {
  public:
    void press(SDL_Scancode sc) { send(SDL_EVENT_KEY_DOWN, sc); }
    void release(SDL_Scancode sc) { send(SDL_EVENT_KEY_UP, sc); }
    void click(Uint8 button, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.button = button;
        manager_.processEvent(e);
    }
    void endTick() { manager_.endTick(); }
    const InputManager& input() const { return manager_; }
    InputManager& manager() { return manager_; }

  private:
    void send(SDL_EventType type, SDL_Scancode sc) {
        SDL_Event e{};
        e.type = type;
        e.key.scancode = sc;
        e.key.down = (type == SDL_EVENT_KEY_DOWN);
        manager_.processEvent(e);
    }
    InputManager manager_;
};

} // namespace pp::test
