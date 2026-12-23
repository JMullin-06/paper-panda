#pragma once
#include "input/InputManager.hpp"

#include <SDL3/SDL.h>

namespace pp {

// Which way an attack points, one step per axis: x -1 left / +1 right, y -1 up / +1 down.
struct Aim {
    int x = 0;
    int y = 0;

    bool any() const {
        return x != 0 || y != 0;
    }
    // Takes over every axis `newer` points along, keeping the other. This is how two arrow
    // presses a few ticks apart become one diagonal.
    void merge(Aim newer) {
        if (newer.x != 0)
            x = newer.x;
        if (newer.y != 0)
            y = newer.y;
    }
    // Unit length (diagonals included), or {0, 0} when not aiming.
    SDL_FPoint direction() const;
    bool operator==(const Aim&) const = default;
};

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
