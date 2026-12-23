#include "ui/Menu.hpp"

#include "core/Camera.hpp"

#include <algorithm>

namespace pp {

void MenuList::setItems(std::vector<MenuItem> items, int selected) {
    items_ = std::move(items);
    const int n = static_cast<int>(items_.size());
    selected_ = n == 0 ? 0 : std::clamp(selected, 0, n - 1);
    if (n > 0 && !items_[static_cast<std::size_t>(selected_)].enabled) {
        for (int step = 1; step < n; ++step) {
            const int i = (selected_ + step) % n;
            if (items_[static_cast<std::size_t>(i)].enabled) {
                selected_ = i;
                break;
            }
        }
    }
}

void MenuList::move(int delta) {
    const int n = static_cast<int>(items_.size());
    if (n == 0)
        return;
    int i = selected_;
    for (int step = 0; step < n; ++step) {
        i = ((i + delta) % n + n) % n;
        if (items_[static_cast<std::size_t>(i)].enabled) {
            selected_ = i;
            return;
        }
    }
}

int firstVisibleRow(int count, int selected, int capacity) {
    if (capacity <= 0 || count <= capacity)
        return 0;
    return std::clamp(selected - capacity / 2, 0, count - capacity);
}

void drawMenu(Renderer& r, int logicalW, int logicalH, const std::string& title,
              const MenuList& menu, const std::string& footer, MenuStyle style,
              const std::vector<std::string>& detail) {
    // A camera at (0,0) makes world-space draw calls behave as screen space.
    const float w = static_cast<float>(logicalW);
    const float h = static_cast<float>(logicalH);
    const Camera screen{w, h};
    constexpr float kColW = 352.f; // fits the longest island name plus its status
    constexpr float kRow = 16.f;
    const float x0 = (w - kColW) * 0.5f;

    float titleY = 36.f, ruleY = 54.f, itemsY = 70.f, footerY = h - 28.f;
    if (style == MenuStyle::Panel) {
        const float panelH = static_cast<float>(menu.items().size()) * kRow + 96.f;
        const float py = (h - panelH) * 0.5f;
        r.fillRect({0.f, 0.f, w, h}, {20, 15, 10, 150}, screen); // dim the game behind
        r.fillRect({x0 - 22.f, py - 2.f, kColW + 44.f, panelH + 4.f}, {60, 45, 35, 255}, screen);
        r.fillRect({x0 - 20.f, py, kColW + 40.f, panelH}, {245, 235, 210, 255}, screen);
        titleY = py + 16.f;
        ruleY = py + 34.f;
        itemsY = py + 50.f;
        footerY = py + panelH - 22.f;
    } else {
        r.fillRect({0.f, 0.f, w, h}, {235, 225, 200, 255}, screen);
    }

    r.drawDebugText((w - static_cast<float>(title.size() * 8)) * 0.5f, titleY, title);
    r.fillRect({x0, ruleY, kColW, 2.f}, {60, 45, 35, 255}, screen);

    const SDL_Color normal{40, 30, 20, 255};
    const SDL_Color dim{150, 140, 130, 255};
    float y = itemsY;
    const auto& items = menu.items();
    const int count = static_cast<int>(items.size());
    const int capacity = style == MenuStyle::Page ? static_cast<int>((footerY - 8.f - itemsY) / kRow) : count;
    const int first = firstVisibleRow(count, menu.selected(), capacity);
    const int last = std::min(count, first + capacity);
    if (first > 0)
        r.drawDebugText(x0 + kColW + 10.f, itemsY, "^", normal);
    if (last < count)
        r.drawDebugText(x0 + kColW + 10.f, itemsY + static_cast<float>(capacity - 1) * kRow, "v", normal);
    for (std::size_t i = static_cast<std::size_t>(first); i < static_cast<std::size_t>(last); ++i) {
        const MenuItem& it = items[i];
        const bool sel = static_cast<int>(i) == menu.selected();
        if (sel)
            r.fillRect({x0 - 6.f, y - 3.f, kColW + 12.f, 14.f}, {250, 225, 150, 255}, screen);
        const SDL_Color c = it.enabled ? normal : dim;
        r.drawDebugText(x0, y, (sel ? "> " : "  ") + it.label, c);
        if (!it.status.empty()) {
            r.drawDebugText(x0 + kColW - static_cast<float>(it.status.size() * 8), y, it.status, c);
        }
        y += kRow;
    }

    if (!detail.empty() && style == MenuStyle::Page) { // a text box describing the highlighted row
        constexpr float kLineH = 12.f;
        const float boxH = static_cast<float>(detail.size()) * kLineH + 14.f;
        const float by = y + 4.f;
        r.fillRect({x0 - 8.f, by - 2.f, kColW + 16.f, boxH + 4.f}, {60, 45, 35, 255}, screen);
        r.fillRect({x0 - 6.f, by, kColW + 12.f, boxH}, {245, 235, 210, 255}, screen);
        for (std::size_t i = 0; i < detail.size(); ++i) {
            r.drawDebugText(x0, by + 7.f + static_cast<float>(i) * kLineH, detail[i]);
        }
    }

    r.drawDebugText((w - static_cast<float>(footer.size() * 8)) * 0.5f, footerY, footer);
}

} // namespace pp