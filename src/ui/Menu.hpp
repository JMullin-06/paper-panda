#pragma once
#include "render/Renderer.hpp"
#include "ui/UiTheme.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp {

struct MenuItem {
    std::string label;
    std::string status; // right-aligned note ("DONE", "LOCKED", ...)
    bool enabled = true;
};

// A vertical list with one selection, shared by the keyboard and the cursor. Keyboard moves
// wrap and skip disabled items; the cursor may rest on a disabled item, which can't be used.
class MenuList {
  public:
    // `selected` is clamped; a disabled selection moves forward to the next enabled item.
    void setItems(std::vector<MenuItem> items, int selected = 0);
    void move(int delta);
    void select(int index); // any item, enabled or not; out of range is ignored

    int selected() const {
        return selected_;
    }
    bool selectedEnabled() const;
    const std::vector<MenuItem>& items() const {
        return items_;
    }

    // Scroll position: the first row drawn. Only long lists ever leave 0.
    int first() const {
        return first_;
    }
    void setFirst(int first);
    // Scrolls just far enough to show the selection, given `capacity` visible rows.
    void showSelected(int capacity);
    // Scrolls by `delta` rows and drags the selection along so it stays visible.
    void scroll(int delta, int capacity);

  private:
    std::vector<MenuItem> items_;
    int selected_ = 0;
    int first_ = 0;
};

enum class MenuStyle {
    Page, // fills the screen
    Panel // a centered panel over the game (pause menu, level overlays)
};

// What surrounds the rows. Drawing and mouse hit-testing both derive from this.
struct MenuFrame {
    int width = 640, height = 360;
    MenuStyle style = MenuStyle::Page;
    std::vector<std::string> header; // Panel only: message lines above the rows
    bool footer = true;
};

struct MenuLayout {
    float x0 = 0.f, columnW = 0.f;
    float titleY = 0.f, ruleY = 0.f, headerY = 0.f, itemsY = 0.f, footerY = 0.f;
    SDL_FRect panel{};
    int first = 0, capacity = 0, count = 0;

    SDL_FRect rowRect(int index) const;
    std::optional<int> rowAt(float x, float y) const;
    // The scroll markers: -1 (up) or +1 (down) when (x, y) is on a visible one, else 0.
    int arrowAt(float x, float y) const;
    SDL_FRect arrowRect(int direction) const;
};

MenuLayout layoutMenu(const MenuList& menu, const MenuFrame& frame);

struct MenuLook {
    std::optional<int> pressed;          // row held down by the mouse button
    std::vector<std::string> detail;     // Page only: text box under the rows
    SDL_Color dim{20, 15, 10, 150};      // Panel only: wash over the game
    bool wash = true;                    // Panel only: false leaves the game undimmed
    const UiTheme* theme = nullptr;      // null: the plain look (a theme brings its own wash)
};

// A bordered sheet, with the theme's inner line if it has one (screen space).
void drawSheet(Renderer& r, const SDL_FRect& at, const UiTheme& theme);

// Draws a menu (screen space).
void drawMenu(Renderer& r, const MenuFrame& frame, const std::string& title, const MenuList& menu,
              const std::string& footer, const MenuLook& look = {});

} // namespace pp
