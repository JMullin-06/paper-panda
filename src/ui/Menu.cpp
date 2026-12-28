#include "ui/Menu.hpp"

#include "core/Camera.hpp"

#include <algorithm>

namespace pp {

namespace {
constexpr float kColumnW = 352.f; // fits the longest island name plus its status
constexpr float kRow = 16.f;
constexpr float kLine = 12.f;

bool inside(const SDL_FRect& r, float x, float y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

constexpr float kBorder = 2.f;
constexpr float kPillarCap = 40.f; // see tools/make_menu_art.py

// A bordered sheet, with the theme's inner line if it has one.
void drawSheet(Renderer& r, const SDL_FRect& at, const UiTheme& t, const Camera& screen) {
    r.fillRect({at.x - kBorder, at.y - kBorder, at.w + 2 * kBorder, at.h + 2 * kBorder}, t.frame,
               screen);
    r.fillRect(at, t.paper, screen);
    if (t.trim.a > 0)
        r.strokeRect({at.x + 3.f, at.y + 3.f, at.w - 6.f, at.h - 6.f}, t.trim, screen);
}

// The crest on top of a panel and a pillar at each side, outside the panel itself.
void drawOrnaments(Renderer& r, const SDL_FRect& panel, const UiTheme& t) {
    if (t.crest) {
        const float w = t.crest.width(), h = t.crest.height();
        r.drawImage(t.crest, {panel.x + (panel.w - w) * 0.5f, panel.y - kBorder - h, w, h});
    }
    if (!t.side)
        return;
    const float w = t.side.width(), h = panel.h + 2 * kBorder;
    const float cap = std::min(kPillarCap, h * 0.5f), middle = h - 2 * cap;
    for (const float x : {panel.x - kBorder - w, panel.x + panel.w + kBorder}) {
        const float y = panel.y - kBorder;
        r.drawRegion(t.side, {0.f, 0.f, w, cap}, {x, y, w, cap}, 255);
        if (middle > 0.f)
            r.drawRegion(t.side, {0.f, kPillarCap, w, middle}, {x, y + cap, w, middle}, 255);
        r.drawRegion(t.side, {0.f, t.side.height() - cap, w, cap}, {x, y + h - cap, w, cap}, 255);
    }
}
} // namespace

void MenuList::setItems(std::vector<MenuItem> items, int selected) {
    items_ = std::move(items);
    first_ = 0;
    const int n = static_cast<int>(items_.size());
    selected_ = n == 0 ? 0 : std::clamp(selected, 0, n - 1);
    if (n > 0 && !selectedEnabled()) {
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

void MenuList::select(int index) {
    if (index >= 0 && index < static_cast<int>(items_.size()))
        selected_ = index;
}

bool MenuList::selectedEnabled() const {
    return selected_ < static_cast<int>(items_.size()) &&
           items_[static_cast<std::size_t>(selected_)].enabled;
}

void MenuList::setFirst(int first) {
    first_ = std::clamp(first, 0, std::max(0, static_cast<int>(items_.size()) - 1));
}

void MenuList::showSelected(int capacity) {
    const int n = static_cast<int>(items_.size());
    if (capacity <= 0 || n <= capacity) {
        first_ = 0;
        return;
    }
    first_ = std::clamp(first_, selected_ - capacity + 1, selected_);
    first_ = std::clamp(first_, 0, n - capacity);
}

void MenuList::scroll(int delta, int capacity) {
    const int n = static_cast<int>(items_.size());
    if (capacity <= 0 || n <= capacity)
        return;
    first_ = std::clamp(first_ + delta, 0, n - capacity);
    selected_ = std::clamp(selected_, first_, first_ + capacity - 1);
}

SDL_FRect MenuLayout::rowRect(int index) const {
    const float y = itemsY + static_cast<float>(index - first) * kRow;
    return {x0 - 6.f, y - 4.f, columnW + 12.f, kRow}; // rows touch: no dead gaps
}

std::optional<int> MenuLayout::rowAt(float x, float y) const {
    for (int i = first; i < std::min(count, first + capacity); ++i) {
        if (inside(rowRect(i), x, y))
            return i;
    }
    return std::nullopt;
}

SDL_FRect MenuLayout::arrowRect(int direction) const {
    const float row = direction < 0 ? 0.f : static_cast<float>(capacity - 1);
    return {x0 + columnW + 6.f, itemsY + row * kRow - 4.f, 20.f, kRow};
}

int MenuLayout::arrowAt(float x, float y) const {
    if (first > 0 && inside(arrowRect(-1), x, y))
        return -1;
    if (first + capacity < count && inside(arrowRect(1), x, y))
        return 1;
    return 0;
}

MenuLayout layoutMenu(const MenuList& menu, const MenuFrame& frame) {
    const float w = static_cast<float>(frame.width);
    const float h = static_cast<float>(frame.height);
    MenuLayout l;
    l.columnW = kColumnW;
    l.x0 = (w - kColumnW) * 0.5f;
    l.count = static_cast<int>(menu.items().size());

    if (frame.style == MenuStyle::Panel) {
        std::size_t longest = 0;
        for (const std::string& line : frame.header) longest = std::max(longest, line.size());
        const float headerH =
            frame.header.empty() ? 0.f : static_cast<float>(frame.header.size()) * kLine + 6.f;
        const float panelW = std::max(kColumnW + 40.f, static_cast<float>(longest * 8) + 32.f);
        const float panelH = 42.f + headerH + static_cast<float>(l.count) * kRow + (frame.footer ? 20.f : 6.f);
        l.panel = {(w - panelW) * 0.5f, (h - panelH) * 0.5f, panelW, panelH};
        l.titleY = l.panel.y + 12.f;
        l.ruleY = l.panel.y + 28.f;
        l.headerY = l.panel.y + 38.f;
        l.itemsY = l.panel.y + 42.f + headerH;
        l.footerY = l.panel.y + panelH - 16.f;
        l.capacity = l.count;
    } else {
        l.panel = {0.f, 0.f, w, h};
        l.titleY = 36.f;
        l.ruleY = 54.f;
        l.itemsY = 70.f;
        l.footerY = h - 28.f;
        l.capacity = static_cast<int>((l.footerY - 8.f - l.itemsY) / kRow);
    }
    l.first = std::clamp(menu.first(), 0, std::max(0, l.count - l.capacity));
    return l;
}

void drawMenu(Renderer& r, const MenuFrame& frame, const std::string& title, const MenuList& menu,
              const std::string& footer, const MenuLook& look) {
    // A camera at (0,0) makes world-space draw calls behave as screen space.
    const float w = static_cast<float>(frame.width);
    const float h = static_cast<float>(frame.height);
    const Camera screen{w, h};
    const MenuLayout l = layoutMenu(menu, frame);
    static const UiTheme kPlain{};
    const UiTheme& t = look.theme ? *look.theme : kPlain;

    if (frame.style == MenuStyle::Panel) {
        r.fillRect({0.f, 0.f, w, h}, look.theme ? t.wash : look.dim, screen);
        drawSheet(r, l.panel, t, screen);
        drawOrnaments(r, l.panel, t);
    } else {
        r.fillRect(l.panel, t.background, screen);
        if (t.page) { // the place's backdrop, with a card for the rows to sit on
            r.drawImage(t.page, l.panel);
            drawSheet(r, {104.f, 18.f, w - 208.f, h - 26.f}, t, screen);
        }
    }

    const auto centered = [&](float y, const std::string& text, SDL_Color color) {
        r.drawDebugText((w - static_cast<float>(text.size() * 8)) * 0.5f, y, text, color);
    };
    centered(l.titleY, title, t.title);
    r.fillRect({l.x0, l.ruleY, l.columnW, 2.f}, t.frame, screen);
    for (std::size_t i = 0; i < frame.header.size(); ++i)
        centered(l.headerY + static_cast<float>(i) * kLine, frame.header[i], t.text);

    const auto& items = menu.items();
    if (l.first > 0)
        r.drawDebugText(l.x0 + l.columnW + 12.f, l.itemsY, "^", t.text);
    if (l.first + l.capacity < l.count) {
        r.drawDebugText(l.x0 + l.columnW + 12.f, l.arrowRect(1).y + 4.f, "v", t.text);
    }
    for (int i = l.first; i < std::min(l.count, l.first + l.capacity); ++i) {
        const MenuItem& it = items[static_cast<std::size_t>(i)];
        const bool sel = i == menu.selected();
        const bool down = sel && it.enabled && look.pressed == i;
        SDL_FRect row = l.rowRect(i);
        const float y = row.y + 4.f + (down ? 1.f : 0.f);
        row.y += 1.f;
        row.h -= 2.f;
        if (sel) { // selected: gold; held down: darker; locked: grey
            const SDL_Color fill = !it.enabled ? t.locked : down ? t.pressed : t.selected;
            r.fillRect(row, fill, screen);
        }
        const SDL_Color c = it.enabled ? t.text : t.dimText;
        const char* marker = !sel ? "  " : it.enabled ? "> " : "x ";
        r.drawDebugText(l.x0, y, marker + it.label, c);
        if (!it.status.empty())
            r.drawDebugText(l.x0 + l.columnW - static_cast<float>(it.status.size() * 8), y, it.status, c);
    }

    if (!look.detail.empty() && frame.style == MenuStyle::Page) { // describes the highlighted row
        const float boxH = static_cast<float>(look.detail.size()) * kLine + 14.f;
        const float by = l.itemsY + static_cast<float>(std::min(l.count, l.capacity)) * kRow + 4.f;
        r.fillRect({l.x0 - 8.f, by - 2.f, l.columnW + 16.f, boxH + 4.f}, t.frame, screen);
        r.fillRect({l.x0 - 6.f, by, l.columnW + 12.f, boxH}, t.paper, screen);
        for (std::size_t i = 0; i < look.detail.size(); ++i)
            r.drawDebugText(l.x0, by + 7.f + static_cast<float>(i) * kLine, look.detail[i], t.text);
    }

    if (frame.footer)
        centered(l.footerY, footer, t.text);
}

} // namespace pp
