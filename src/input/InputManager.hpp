#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <optional>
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

// A keyboard key bound to an action. Mouse buttons can't be bound: they are reserved for
// the interface, so no click can ever reach a gameplay action.
struct Binding {
    int code = 0; // SDL_Scancode

    static Binding key(SDL_Scancode sc) {
        return {static_cast<int>(sc)};
    }
    bool operator==(const Binding&) const = default;
};

// One list per action, as stored in the save file.
using BindingTable = std::array<std::vector<Binding>, kActionCount>;

// The mouse / trackpad, used only by menus (never bound to an action). Positions are in
// logical (640x360) coordinates; the flags cover one update step.
struct Pointer {
    float x = -1.f, y = -1.f;
    bool moved = false;                  // the cursor actually changed position
    bool pressed = false;                // left button went down ...
    float pressX = -1.f, pressY = -1.f;  // ... here
    bool released = false;               // left button came up ...
    float releaseX = -1.f, releaseY = -1.f;
    int wheel = 0; // whole scroll steps, positive = up
};

struct RebindResult {
    bool applied = true;
    std::optional<Action> conflict; // the other action that was using the key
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

    const Pointer& pointer() const {
        return pointer_;
    }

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

    // Gives `a` the single key `key`. An action already using it takes over `a`'s old key,
    // or just gives the key up if `a` had none. Refused (nothing changes) when that would
    // leave an action that needs a key without one.
    RebindResult rebind(Action a, const Binding& key);
    // Applies bindings from a save. An empty list means "use the default", and that default
    // key is taken away from any other action, so old saves can't end up with clashes.
    void applySavedBindings(const BindingTable& saved);

  private:
    static constexpr std::size_t idx(Action a) {
        return static_cast<std::size_t>(a);
    }
    bool isDown(const Binding& b) const;
    void dispatch(const Binding& b, bool isPress);
    static BindingTable defaultBindings();

    BindingTable bindings_;
    std::array<bool, SDL_SCANCODE_COUNT> keys_{};
    std::array<bool, SDL_SCANCODE_COUNT> keyEdges_{};
    bool holdEdges_ = false;
    std::array<bool, kActionCount> pressed_{};
    std::array<bool, kActionCount> released_{};
    Pointer pointer_;
    float wheelRemainder_ = 0.f; // trackpads scroll in fractions of a step
};

} // namespace pp