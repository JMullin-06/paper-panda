#include "ui/screens/TabbedList.hpp"

#include <algorithm>

namespace pp::screens {

namespace {
constexpr float kScreenW = 640.f, kScreenH = 360.f;
} // namespace

SDL_FRect tabRect(const TabbedLayout& l, int index, int tabCount) {
    const float total = static_cast<float>(tabCount) * (l.tabW + l.tabGap) - l.tabGap;
    return {(kScreenW - total) * 0.5f + static_cast<float>(index) * (l.tabW + l.tabGap), l.tabY,
            l.tabW, 20.f};
}

std::vector<SDL_FRect> tabbedHitRects(const TabbedLayout& l, int entryCount, int selected,
                                      int tabCount) {
    const int anchor = selected < entryCount ? selected : 0;
    const int first = std::max(0, anchor - l.visibleRows + 1);
    std::vector<SDL_FRect> rects;
    for (int i = 0; i < entryCount; ++i) {
        SDL_FRect row{0.f, 0.f, 0.f, 0.f};
        if (i >= first && i < first + l.visibleRows) {
            row = l.firstRow;
            row.y += static_cast<float>(i - first) * l.rowStep;
        }
        rects.push_back(row);
    }
    rects.push_back(l.back);
    for (int i = 0; i < tabCount; ++i)
        rects.push_back(tabRect(l, i, tabCount));
    return rects;
}

int stepTabbedRow(int selected, int delta, int entryCount) {
    const int rows = entryCount + 1; // the entries and Back
    if (selected >= rows)
        return delta > 0 ? 0 : entryCount; // from a tab
    return ((selected + delta) % rows + rows) % rows;
}

void drawBox(Renderer& r, const SDL_FRect& at, SDL_Color border, SDL_Color fill) {
    const Camera screen{kScreenW, kScreenH};
    r.fillRect(at, border, screen);
    r.fillRect({at.x + 2.f, at.y + 2.f, at.w - 4.f, at.h - 4.f}, fill, screen);
}

void drawCentered(Renderer& r, float x, float y, const std::string& text, SDL_Color color) {
    r.drawDebugText(x - static_cast<float>(text.size() * 8) * 0.5f, y, text, color);
}

void drawTabBar(Renderer& r, const std::vector<SDL_FRect>& rects, int entryCount,
                const std::vector<std::string>& names, int open, int selected,
                std::optional<int> pressed, const TabbedColors& c) {
    const Camera screen{kScreenW, kScreenH};
    const auto fill = [&](int row, SDL_Color idle) {
        if (selected != row)
            return idle;
        return pressed == row ? c.pressed : c.selected;
    };
    const SDL_FRect& back = rects[static_cast<std::size_t>(entryCount)];
    drawBox(r, back, c.ink, fill(entryCount, c.paper));
    drawCentered(r, back.x + back.w * 0.5f, back.y + (back.h - 8.f) * 0.5f, "Back", c.ink);

    for (int i = 0; i < static_cast<int>(names.size()); ++i) {
        const int row = entryCount + 1 + i;
        const SDL_FRect& a = rects[static_cast<std::size_t>(row)];
        drawBox(r, a, c.ink, fill(row, i == open ? c.paper : c.idleTab));
        if (i == open)
            r.fillRect({a.x + 8.f, a.y + a.h + 1.f, a.w - 16.f, 3.f}, c.ink, screen);
        drawCentered(r, a.x + a.w * 0.5f, a.y + 6.f, names[static_cast<std::size_t>(i)], c.ink);
    }
}

} // namespace pp::screens
