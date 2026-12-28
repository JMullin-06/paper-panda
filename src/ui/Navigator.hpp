#pragma once
#include "input/InputManager.hpp"
#include "ui/Menu.hpp"

#include <optional>
#include <span>

namespace pp {

// The keyboard intents of one update step; which keys mean what is the caller's business.
struct NavKeys {
    bool up = false, down = false, left = false, right = false, confirm = false;
};

struct NavResult {
    bool moved = false;     // the highlight changed
    bool activated = false; // use the selected item
    bool blocked = false;   // tried to use a disabled item
    bool clicked = false;   // `activated` came from the mouse
    int valueSide = 0;      // clicked on the status text: -1 its left half, +1 its right half
    int direction = 0;      // left/right keys, for changing a value
};

// The one set of navigation rules every menu follows:
//  - keys move the highlight; the cursor moves it only when the cursor itself moves;
//  - a click is a press and release on the same row, and does nothing anywhere else;
//  - disabled rows can be highlighted by the cursor but never used.
class Navigator {
  public:
    // Call whenever a screen opens or is rebuilt, so a press on the old one can't carry over.
    void reset() {
        pressedRow_.reset();
        pressedArrow_ = 0;
    }
    NavResult update(MenuList& menu, const MenuFrame& frame, const NavKeys& keys, const Pointer& pointer);
    // For screens whose rows are scattered (the map): areas[i] belongs to row i. Arrows jump to
    // the nearest area in that direction, locked ones included, so they can be read.
    NavResult updateSpatial(MenuList& menu, std::span<const SDL_FRect> areas, const NavKeys& keys,
                            const Pointer& pointer);
    std::optional<int> pressed() const {
        return pressedRow_;
    }

  private:
    std::optional<int> pressedRow_;
    int pressedArrow_ = 0;
};

} // namespace pp
