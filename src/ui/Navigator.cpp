#include "ui/Navigator.hpp"

#include <cmath>

namespace pp {

namespace {
std::optional<int> areaAt(std::span<const SDL_FRect> areas, float x, float y) {
    const SDL_FPoint p{x, y};
    for (std::size_t i = 0; i < areas.size(); ++i) {
        if (SDL_PointInRectFloat(&p, &areas[i])) return static_cast<int>(i);
    }
    return std::nullopt;
}

// The closest area roughly toward (dx, dy), favouring ones that are near and ahead.
std::optional<int> neighbour(std::span<const SDL_FRect> areas, int from, float dx, float dy) {
    const auto centre = [&](std::size_t i) {
        return SDL_FPoint{areas[i].x + areas[i].w * 0.5f, areas[i].y + areas[i].h * 0.5f};
    };
    const SDL_FPoint a = centre(static_cast<std::size_t>(from));
    std::optional<int> best;
    float bestScore = 0.f;
    for (std::size_t i = 0; i < areas.size(); ++i) {
        const SDL_FPoint b = centre(i);
        const float along = (b.x - a.x) * dx + (b.y - a.y) * dy;
        const float across = std::abs((b.x - a.x) * dy - (b.y - a.y) * dx);
        if (along <= 0.f || along < across * 0.5f) continue;
        const float score = (along * along + across * across) / along; // near, and ahead
        if (!best || score < bestScore) {
            best = static_cast<int>(i);
            bestScore = score;
        }
    }
    return best;
}
} // namespace

NavResult Navigator::updateSpatial(MenuList& menu, std::span<const SDL_FRect> areas,
                                   const NavKeys& keys, const Pointer& p) {
    NavResult result;
    const int before = menu.selected();
    const auto hover = [&](float x, float y) {
        if (const auto i = areaAt(areas, x, y)) menu.select(*i);
    };
    if (p.moved) hover(p.x, p.y);
    if (p.pressed) {
        pressedRow_ = areaAt(areas, p.pressX, p.pressY);
        hover(p.pressX, p.pressY);
    }
    if (p.released) {
        if (pressedRow_ && areaAt(areas, p.releaseX, p.releaseY) == pressedRow_) {
            menu.select(*pressedRow_);
            result.activated = result.clicked = menu.selectedEnabled();
            result.blocked = !result.activated;
        }
        reset();
    }

    const float dx = static_cast<float>((keys.right ? 1 : 0) - (keys.left ? 1 : 0));
    const float dy = static_cast<float>((keys.down ? 1 : 0) - (keys.up ? 1 : 0));
    if ((dx != 0.f) != (dy != 0.f)) { // one direction at a time
        if (const auto next = neighbour(areas, menu.selected(), dx, dy)) menu.select(*next);
    }
    if (keys.confirm && !result.activated) {
        if (menu.selectedEnabled())
            result.activated = true;
        else
            result.blocked = true;
    }
    result.moved = menu.selected() != before;
    return result;
}

NavResult Navigator::update(MenuList& menu, const MenuFrame& frame, const NavKeys& keys,
                            const Pointer& p) {
    NavResult result;
    const int before = menu.selected();
    MenuLayout layout = layoutMenu(menu, frame);
    const auto hover = [&](float x, float y) {
        if (const auto row = layout.rowAt(x, y))
            menu.select(*row);
    };
    const auto scroll = [&](int delta) {
        menu.scroll(delta, layout.capacity);
        layout = layoutMenu(menu, frame);
    };

    if (p.wheel != 0) {
        scroll(-p.wheel);
        hover(p.x, p.y); // another row is now under the cursor
    }
    if (p.moved)
        hover(p.x, p.y);
    if (p.pressed) {
        pressedRow_ = layout.rowAt(p.pressX, p.pressY);
        pressedArrow_ = layout.arrowAt(p.pressX, p.pressY);
        hover(p.pressX, p.pressY);
    }
    if (p.released) {
        if (pressedRow_ && layout.rowAt(p.releaseX, p.releaseY) == pressedRow_) {
            menu.select(*pressedRow_);
            if (menu.selectedEnabled()) {
                result.activated = result.clicked = true;
                const std::string& status = menu.items()[static_cast<std::size_t>(menu.selected())].status;
                const float width = static_cast<float>(status.size() * 8);
                const float left = layout.x0 + layout.columnW - width;
                if (!status.empty() && p.releaseX >= left - 8.f)
                    result.valueSide = p.releaseX < left + width * 0.5f ? -1 : 1;
            } else {
                result.blocked = true;
            }
        } else if (pressedArrow_ != 0 && layout.arrowAt(p.releaseX, p.releaseY) == pressedArrow_) {
            scroll(pressedArrow_);
        }
        reset();
    }

    if (keys.up || keys.down) {
        if (keys.up)
            menu.move(-1);
        if (keys.down)
            menu.move(1);
        menu.showSelected(layout.capacity);
    }
    if (keys.confirm && !result.activated) {
        if (menu.selectedEnabled())
            result.activated = true;
        else
            result.blocked = true;
    }
    if (menu.selectedEnabled())
        result.direction = (keys.right ? 1 : 0) - (keys.left ? 1 : 0);
    result.moved = menu.selected() != before;
    return result;
}

} // namespace pp
