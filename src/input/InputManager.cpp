#include "input/InputManager.hpp"

namespace pp {

InputManager::InputManager() {
    resetToDefaults();
}

void InputManager::resetToDefaults() {
    using B = Binding;
    bindings_[idx(Action::MoveLeft)] = {B::key(SDL_SCANCODE_A)};
    bindings_[idx(Action::MoveRight)] = {B::key(SDL_SCANCODE_D)};
    bindings_[idx(Action::MoveUp)] = {B::key(SDL_SCANCODE_W)};
    bindings_[idx(Action::MoveDown)] = {B::key(SDL_SCANCODE_S)};
    bindings_[idx(Action::Jump)] = {B::key(SDL_SCANCODE_SPACE)};
    bindings_[idx(Action::Sprint)] = {B::key(SDL_SCANCODE_LSHIFT), B::key(SDL_SCANCODE_RSHIFT)};
    bindings_[idx(Action::SwordAttack)] = {B::mouse(SDL_BUTTON_LEFT)};
    bindings_[idx(Action::BoomerangThrow)] = {B::mouse(SDL_BUTTON_RIGHT)};
    bindings_[idx(Action::Interact)] = {B::key(SDL_SCANCODE_E)};
    bindings_[idx(Action::Pause)] = {B::key(SDL_SCANCODE_ESCAPE)};
    bindings_[idx(Action::AttackUp)] = {B::key(SDL_SCANCODE_UP)};
    bindings_[idx(Action::AttackDown)] = {B::key(SDL_SCANCODE_DOWN)};
    bindings_[idx(Action::AttackLeft)] = {B::key(SDL_SCANCODE_LEFT)};
    bindings_[idx(Action::AttackRight)] = {B::key(SDL_SCANCODE_RIGHT)};
    bindings_[idx(Action::WeaponMelee)] = {B::key(SDL_SCANCODE_1)};
    bindings_[idx(Action::WeaponRanged)] = {B::key(SDL_SCANCODE_2)};
    bindings_[idx(Action::WeaponMagic)] = {B::key(SDL_SCANCODE_3)};
}

void InputManager::setBindings(Action a, std::vector<Binding> bindings) {
    bindings_[idx(a)] = std::move(bindings);
}

const std::vector<Binding>& InputManager::bindings(Action a) const {
    return bindings_[idx(a)];
}

bool InputManager::isDown(const Binding& b) const {
    if (b.device == Binding::Device::Key) {
        return b.code >= 0 && b.code < SDL_SCANCODE_COUNT && keys_[b.code];
    }
    return b.code >= 0 && b.code < static_cast<int>(mouse_.size()) && mouse_[b.code];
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
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.button >= mouse_.size())
            break;
        mouse_[e.button.button] = true;
        dispatch(Binding::mouse(e.button.button), true);
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e.button.button >= mouse_.size())
            break;
        mouse_[e.button.button] = false;
        dispatch(Binding::mouse(e.button.button), false);
        break;
    }
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        // Avoid "stuck" keys when the window loses focus mid-press.
        keys_.fill(false);
        mouse_.fill(false);
        break;
    default:
        break;
    }
}

void InputManager::endTick() {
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