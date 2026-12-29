#include "input/InputManager.hpp"

#include <algorithm>

namespace pp {

InputManager::InputManager() {
    resetToDefaults();
}

BindingTable InputManager::defaultBindings() {
    using B = Binding;
    BindingTable t;
    t[idx(Action::MoveLeft)] = {B::key(SDL_SCANCODE_A)};
    t[idx(Action::MoveRight)] = {B::key(SDL_SCANCODE_D)};
    t[idx(Action::MoveUp)] = {B::key(SDL_SCANCODE_W)};
    t[idx(Action::MoveDown)] = {B::key(SDL_SCANCODE_S)};
    t[idx(Action::Jump)] = {B::key(SDL_SCANCODE_SPACE)};
    t[idx(Action::Sprint)] = {B::key(SDL_SCANCODE_LSHIFT), B::key(SDL_SCANCODE_RSHIFT)};
    // SwordAttack and BoomerangThrow ("attack straight ahead") start unbound: the arrow
    // keys already attack. Players may give them a key in the Controls menu.
    t[idx(Action::Interact)] = {B::key(SDL_SCANCODE_E)};
    t[idx(Action::Pause)] = {B::key(SDL_SCANCODE_ESCAPE)};
    t[idx(Action::AttackUp)] = {B::key(SDL_SCANCODE_UP)};
    t[idx(Action::AttackDown)] = {B::key(SDL_SCANCODE_DOWN)};
    t[idx(Action::AttackLeft)] = {B::key(SDL_SCANCODE_LEFT)};
    t[idx(Action::AttackRight)] = {B::key(SDL_SCANCODE_RIGHT)};
    t[idx(Action::WeaponMelee)] = {B::key(SDL_SCANCODE_1)};
    t[idx(Action::WeaponRanged)] = {B::key(SDL_SCANCODE_2)};
    t[idx(Action::WeaponMagic)] = {B::key(SDL_SCANCODE_3)};
    return t;
}

void InputManager::resetToDefaults() {
    bindings_ = defaultBindings();
}

RebindResult InputManager::rebind(Action action, const Binding& key) {
    const BindingTable defaults = defaultBindings();
    const std::vector<Binding> old = bindings_[idx(action)];
    const auto uses = [&](std::size_t i) {
        return i != idx(action) &&
               std::find(bindings_[i].begin(), bindings_[i].end(), key) != bindings_[i].end();
    };

    if (old.empty()) { // nothing to swap back, so check nobody would be stranded
        for (std::size_t i = 0; i < kActionCount; ++i) {
            if (uses(i) && bindings_[i].size() == 1 && !defaults[i].empty())
                return {false, static_cast<Action>(i)};
        }
    }

    RebindResult result;
    for (std::size_t i = 0; i < kActionCount; ++i) {
        if (!uses(i))
            continue;
        std::vector<Binding> list;
        for (Binding b : bindings_[i]) {
            if (b == key) {
                if (old.empty())
                    continue;
                b = old.front();
            }
            if (std::find(list.begin(), list.end(), b) == list.end())
                list.push_back(b);
        }
        bindings_[i] = std::move(list);
        result.conflict = static_cast<Action>(i);
    }
    bindings_[idx(action)] = {key};
    return result;
}

void InputManager::applySavedBindings(const BindingTable& saved) {
    const BindingTable defaults = defaultBindings();
    bindings_ = defaults;
    for (std::size_t i = 0; i < kActionCount; ++i) {
        if (!saved[i].empty())
            bindings_[i] = saved[i];
    }
    for (std::size_t i = 0; i < kActionCount; ++i) {
        if (!saved[i].empty())
            continue;
        for (std::size_t j = 0; j < kActionCount; ++j) {
            if (saved[j].empty())
                continue;
            for (const Binding& claimed : defaults[i])
                std::erase(bindings_[j], claimed);
        }
    }
    for (std::size_t i = 0; i < kActionCount; ++i) {
        if (bindings_[i].empty())
            bindings_[i] = defaults[i];
    }
}

void InputManager::setBindings(Action a, std::vector<Binding> bindings) {
    bindings_[idx(a)] = std::move(bindings);
}

const std::vector<Binding>& InputManager::bindings(Action a) const {
    return bindings_[idx(a)];
}

bool InputManager::isDown(const Binding& b) const {
    return b.code >= 0 && b.code < SDL_SCANCODE_COUNT && keys_[b.code];
}

void InputManager::dispatch(const Binding& b, bool isPress) {
    for (std::size_t i = 0; i < kActionCount; ++i) {
        for (const Binding& bound : bindings_[i]) {
            if (bound == b) {
                (isPress ? pressed_ : released_)[i] = true;
                break;
            }
        }
    }
}

void InputManager::processEvent(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: {
        if (e.key.repeat)
            break; // ignore OS key repeat
        const int sc = static_cast<int>(e.key.scancode);
        if (sc <= 0 || sc >= SDL_SCANCODE_COUNT)
            break;
        keys_[sc] = true;
        keyEdges_[static_cast<std::size_t>(sc)] = true;
        dispatch(Binding::key(e.key.scancode), true);
        break;
    }
    case SDL_EVENT_KEY_UP: {
        const int sc = static_cast<int>(e.key.scancode);
        if (sc <= 0 || sc >= SDL_SCANCODE_COUNT)
            break;
        keys_[sc] = false;
        dispatch(Binding::key(e.key.scancode), false);
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.x != pointer_.x || e.motion.y != pointer_.y) {
            pointer_.x = e.motion.x;
            pointer_.y = e.motion.y;
            pointer_.moved = true;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button != SDL_BUTTON_LEFT)
            break;
        pointer_.pressed = true;
        pointer_.x = pointer_.pressX = e.button.x;
        pointer_.y = pointer_.pressY = e.button.y;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button != SDL_BUTTON_LEFT)
            break;
        pointer_.released = true;
        pointer_.x = pointer_.releaseX = e.button.x;
        pointer_.y = pointer_.releaseY = e.button.y;
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        wheelRemainder_ += e.wheel.y;
        const int steps = static_cast<int>(wheelRemainder_); // toward zero
        wheelRemainder_ -= static_cast<float>(steps);
        pointer_.wheel += steps;
        break;
    }
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_HIDDEN:
        // Avoid "stuck" keys when the window loses focus or is hidden mid-press.
        keys_.fill(false);
        pointer_.pressed = pointer_.released = false;
        break;
    default:
        break;
    }
}

void InputManager::endTick() {
    // Clicks are never held over a hit-stop: a click during play must not reach a later menu.
    pointer_.moved = pointer_.pressed = pointer_.released = false;
    pointer_.wheel = 0;
    if (holdEdges_)
        return;
    pressed_.fill(false);
    released_.fill(false);
    keyEdges_.fill(false);
}

bool InputManager::keyPressed(SDL_Scancode sc) const {
    const int i = static_cast<int>(sc);
    return i > 0 && i < SDL_SCANCODE_COUNT && keyEdges_[static_cast<std::size_t>(i)];
}

bool InputManager::down(Action a) const {
    for (const Binding& b : bindings_[idx(a)]) {
        if (isDown(b))
            return true;
    }
    return false;
}

bool InputManager::pressed(Action a) const {
    return pressed_[idx(a)];
}
bool InputManager::released(Action a) const {
    return released_[idx(a)];
}

float InputManager::axisX() const {
    return (down(Action::MoveRight) ? 1.f : 0.f) - (down(Action::MoveLeft) ? 1.f : 0.f);
}

float InputManager::axisY() const {
    return (down(Action::MoveDown) ? 1.f : 0.f) - (down(Action::MoveUp) ? 1.f : 0.f);
}

} // namespace pp