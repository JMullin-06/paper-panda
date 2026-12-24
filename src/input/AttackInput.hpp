#pragma once
#include "combat/Hit.hpp"
#include "input/InputManager.hpp"

#include <SDL3/SDL.h>

namespace pp {

// Turns the four attack actions into an Aim. Holding opposite keys, the last one pressed wins.
class AttackInput {
  public:
    // Call once per tick, before asking for held() or pressed().
    void update(const InputManager& in);

    Aim held() const {
        return held_;
    }
    // Axes pressed this tick. any() is true only for a fresh press, so holding never repeats.
    Aim pressed() const {
        return pressed_;
    }
    // The aim of an attack starting now: what was just pressed, completed by what is held.
    Aim aim() const {
        Aim a = held_;
        a.merge(pressed_);
        return a;
    }

  private:
    Aim held_, pressed_;
    int lastX_ = 1, lastY_ = -1;
};

} // namespace pp
