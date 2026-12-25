#include "ui/Navigator.hpp"

namespace pp {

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
