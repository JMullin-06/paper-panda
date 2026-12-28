#pragma once
// A row of tabs over a scrolling list, shared by the inventory and the Item Shop.
// The MenuList rows are the open tab's entries, then Back, then one per tab.
#include "render/Renderer.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pp::screens {

struct TabbedLayout {
    SDL_FRect back;
    float tabY, tabW, tabGap; // tabs are centred on the screen
    SDL_FRect firstRow;
    float rowStep;
    int visibleRows;
};

SDL_FRect tabRect(const TabbedLayout& layout, int index, int tabCount);
// One area per menu row. Long lists scroll to keep `selected` in view; hidden rows are empty.
std::vector<SDL_FRect> tabbedHitRects(const TabbedLayout& layout, int entryCount, int selected,
                                      int tabCount);
// Up and down move through the entries and Back, wrapping.
int stepTabbedRow(int selected, int delta, int entryCount);

struct TabbedColors {
    SDL_Color ink, paper, idleTab, selected, pressed;
};

// Back and the tabs. `rects` come from tabbedHitRects.
void drawTabBar(Renderer& r, const std::vector<SDL_FRect>& rects, int entryCount,
                const std::vector<std::string>& names, int open, int selected,
                std::optional<int> pressed, const TabbedColors& colors);
// A bordered box, and a line of text centred on x.
void drawBox(Renderer& r, const SDL_FRect& at, SDL_Color border, SDL_Color fill);
void drawCentered(Renderer& r, float x, float y, const std::string& text, SDL_Color color);

} // namespace pp::screens
