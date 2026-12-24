#pragma once
#include "render/Renderer.hpp"

#include <string>
#include <vector>

namespace pp {

struct MenuItem {
    std::string label;
    std::string status; // right-aligned note ("DONE", "LOCKED", ...)
    bool enabled = true;
};

// A vertical list with a selection that wraps and skips disabled items.
class MenuList {
  public:
    // `selected` is clamped; a disabled selection moves forward to the next enabled item.
    void setItems(std::vector<MenuItem> items, int selected = 0);
    void move(int delta);

    int selected() const {
        return selected_;
    }
    const std::vector<MenuItem>& items() const {
        return items_;
    }

  private:
    std::vector<MenuItem> items_;
    int selected_ = 0;
};

enum class MenuStyle {
    Page, // fills the screen
    Panel // a centered panel over the dimmed game (pause menu)
};

// First row to draw when only `capacity` of `count` rows fit, keeping `selected` in view.
int firstVisibleRow(int count, int selected, int capacity);

// Draws a menu (screen space).
void drawMenu(Renderer& r, int logicalW, int logicalH, const std::string& title,
              const MenuList& menu, const std::string& footer,
              MenuStyle style = MenuStyle::Page,
              const std::vector<std::string>& detail = {});

} // namespace pp