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

void drawMenu(Renderer& r, int logicalW, int logicalH, const std::string& title,
              const MenuList& menu, const std::string& footer) {
    // A camera at (0,0) makes world-space draw calls behave as screen space.
    const float w = static_cast<float>(logicalW);
    const float h = static_cast<float>(logicalH);
    const Camera screen{w, h};
    constexpr float kColW = 320.f;
    const float x0 = (w - kColW) * 0.5f;

    r.fillRect({0.f, 0.f, w, h}, {235, 225, 200, 255}, screen);
    r.drawDebugText((w - static_cast<float>(title.size() * 8)) * 0.5f, 36.f, title);
    r.fillRect({x0, 54.f, kColW, 2.f}, {60, 45, 35, 255}, screen);

    const SDL_Color normal{40, 30, 20, 255};
    const SDL_Color dim{150, 140, 130, 255};
    float y = 70.f;
    const auto& items = menu.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const MenuItem& it = items[i];
        const bool sel = static_cast<int>(i) == menu.selected();
        if (sel)
            r.fillRect({x0 - 6.f, y - 3.f, kColW + 12.f, 14.f}, {250, 225, 150, 255}, screen);
        const SDL_Color c = it.enabled ? normal : dim;
        r.drawDebugText(x0, y, (sel ? "> " : "  ") + it.label, c);
        if (!it.status.empty()) {
            r.drawDebugText(x0 + kColW - static_cast<float>(it.status.size() * 8), y, it.status, c);
        }
        y += 16.f;
    }

    r.drawDebugText((w - static_cast<float>(footer.size() * 8)) * 0.5f, h - 28.f, footer);
}

} // namespace pp