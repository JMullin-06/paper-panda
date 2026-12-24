#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <vector>

namespace pp {

enum class Action : std::size_t {
    MoveLeft,
    MoveRight,
    MoveUp,
    MoveDown,
    Jump,
    Sprint,
    SwordAttack,
    BoomerangThrow,
    Interact,
    Pause,
    AttackUp,
    AttackDown,
    AttackLeft,
    AttackRight,
    WeaponMelee,
    WeaponRanged,
    WeaponMagic,
    Count
};
constexpr std::size_t kActionCount = static_cast<std::size_t>(Action::Count);

// Stable ids used in the save file (never reorder or rename these).
inline constexpr std::array<const char*, kActionCount> kActionIds = {
    "moveLeft", "moveRight", "moveUp",   "moveDown",       "jump",
    "sprint",   "swordAttack", "boomerangThrow", "interact", "pause",
    "attackUp", "attackDown", "attackLeft", "attackRight",
    "weaponMelee", "weaponRanged", "weaponMagic"};

// A single physical input: a keyboard scancode or a mouse button.
struct Binding {
    enum class Device { Key, Mouse };
    Device device = Device::Key;
    int code = 0;

    static Binding key(SDL_Scancode sc) {
        return {Device::Key, static_cast<int>(sc)};
    }
    static Binding mouse(int button) {
        return {Device::Mouse, button};
    }
    bool operator==(const Binding&) const = default;
};

class InputManager {
  public:
    InputManager();

    // Feed every SDL event here from the main loop.
    void processEvent(const SDL_Event& e);
    // Call after each fixed update step to clear pressed/released edges.
    void endTick();

    bool down(Action a) const;     // currently held
    bool pressed(Action a) const;  // went down since the last endTick()
    bool released(Action a) const; // went up since the last endTick()

    // While true, endTick() keeps the press/release edges instead of clearing them.
    // Hit-stop uses this so inputs made during a freeze are delivered afterwards.
    void setHoldEdges(bool hold) {
        holdEdges_ = hold;
    }

    // Raw key press edge (for menu fallbacks that must work whatever the bindings are).
    bool keyPressed(SDL_Scancode sc) const;

    // -1, 0 or +1 from the MoveLeft/MoveRight (and Up/Down) actions.
    float axisX() const;
    float axisY() const;

    // Rebinding API (used by the settings menu and save system later).
    void setBindings(Action a, std::vector<Binding> bindings);
    const std::vector<Binding>& bindings(Action a) const;
    void resetToDefaults();

  private:
    static constexpr std::size_t idx(Action a) {
        return static_cast<std::size_t>(a);
    }
    bool isDown(const Binding& b) const;
    void dispatch(const Binding& b, bool isPress);

    std::array<std::vector<Binding>, kActionCount> bindings_;
    std::array<bool, SDL_SCANCODE_COUNT> keys_{};
    std::array<bool, SDL_SCANCODE_COUNT> keyEdges_{};
    bool holdEdges_ = false;
    std::array<bool, 8> mouse_{};
    std::array<bool, kActionCount> pressed_{};
    std::array<bool, kActionCount> released_{};
};

} // namespace pp