// Unit: the navigation rules every menu shares (keys, hover, click, wheel, locked rows).
#include "ui/Navigator.hpp"

#include <gtest/gtest.h>

using namespace pp;

namespace {

class NavigatorTest : public ::testing::Test {
  protected:
    NavigatorTest() {
        menu.setItems({{"A", "", true}, {"B", "", false}, {"C", "< 50% >", true}});
    }

    SDL_FPoint middle(int row) const {
        const SDL_FRect r = layoutMenu(menu, frame).rowRect(row);
        return {r.x + 20.f, r.y + r.h * 0.5f};
    }
    NavResult send(const Pointer& p, const NavKeys& k = {}) {
        return nav.update(menu, frame, k, p);
    }
    NavResult hover(SDL_FPoint at) {
        Pointer p;
        p.x = at.x;
        p.y = at.y;
        p.moved = true;
        return send(p);
    }
    NavResult press(SDL_FPoint at) {
        Pointer p;
        p.x = p.pressX = at.x;
        p.y = p.pressY = at.y;
        p.pressed = true;
        return send(p);
    }
    NavResult release(SDL_FPoint at) {
        Pointer p;
        p.x = p.releaseX = at.x;
        p.y = p.releaseY = at.y;
        p.released = true;
        return send(p);
    }
    NavResult key(bool NavKeys::*which) {
        NavKeys k;
        k.*which = true;
        return send(Pointer{}, k);
    }

    MenuList menu;
    MenuFrame frame;
    Navigator nav;
};

TEST_F(NavigatorTest, HoverAndKeysMoveTheSameHighlight) {
    EXPECT_TRUE(hover(middle(2)).moved);
    EXPECT_EQ(menu.selected(), 2);
    key(&NavKeys::down); // wraps, from where the cursor left it
    EXPECT_EQ(menu.selected(), 0);
    hover(middle(2));
    EXPECT_EQ(menu.selected(), 2);
    key(&NavKeys::up); // keys still skip the locked row
    EXPECT_EQ(menu.selected(), 0);
}

TEST_F(NavigatorTest, AStillCursorNeverTakesTheHighlightBack) {
    hover(middle(2));
    key(&NavKeys::down);
    Pointer still;
    still.x = middle(2).x;
    still.y = middle(2).y;
    send(still);
    EXPECT_EQ(menu.selected(), 0);
}

TEST_F(NavigatorTest, AClickActivatesOnlyWhenPressedAndReleasedOnTheSameRow) {
    EXPECT_FALSE(press(middle(0)).activated) << "not until release";
    EXPECT_EQ(nav.pressed(), 0);
    const auto r = release(middle(0));
    EXPECT_TRUE(r.activated && r.clicked);
    EXPECT_FALSE(nav.pressed());

    press(middle(0));
    EXPECT_FALSE(release(middle(2)).activated) << "dragged away";
    press({5.f, 5.f});
    EXPECT_FALSE(release(middle(0)).activated) << "pressed outside";
}

TEST_F(NavigatorTest, ClickingEmptySpaceChangesNothing) {
    menu.select(2);
    press({5.f, 5.f});
    const auto r = release({5.f, 5.f});
    EXPECT_FALSE(r.activated || r.blocked || r.moved);
    EXPECT_EQ(menu.selected(), 2);
}

TEST_F(NavigatorTest, LockedRowsHighlightButCannotBeUsed) {
    hover(middle(1));
    EXPECT_EQ(menu.selected(), 1);
    press(middle(1));
    auto r = release(middle(1));
    EXPECT_TRUE(r.blocked);
    EXPECT_FALSE(r.activated);
    r = key(&NavKeys::confirm);
    EXPECT_TRUE(r.blocked);
    EXPECT_FALSE(r.activated);
    EXPECT_EQ(key(&NavKeys::right).direction, 0);
}

TEST_F(NavigatorTest, EnterActivatesTheHighlightedRow) {
    const auto r = key(&NavKeys::confirm);
    EXPECT_TRUE(r.activated);
    EXPECT_FALSE(r.clicked);
}

TEST_F(NavigatorTest, ResetForgetsAPressFromThePreviousScreen) {
    press(middle(0));
    nav.reset();
    EXPECT_FALSE(release(middle(0)).activated);
}

TEST_F(NavigatorTest, ClickingAValueReportsWhichSide) {
    const MenuLayout l = layoutMenu(menu, frame);
    const float y = middle(2).y;
    const float left = l.x0 + l.columnW - 7 * 8.f;
    press({left + 2.f, y});
    EXPECT_EQ(release({left + 2.f, y}).valueSide, -1);
    press({left + 50.f, y});
    EXPECT_EQ(release({left + 50.f, y}).valueSide, 1);
    press(middle(2));
    EXPECT_EQ(release(middle(2)).valueSide, 0) << "the label is not the value";
}

TEST_F(NavigatorTest, LongListsScrollByWheelAndByTheArrowsButNeverByHovering) {
    menu.setItems(std::vector<MenuItem>(19, {"row", "", true}));
    const MenuLayout l = layoutMenu(menu, frame);
    ASSERT_LT(l.capacity, 19);
    hover(middle(l.capacity - 1));
    EXPECT_EQ(menu.first(), 0);

    Pointer down;
    down.wheel = -2;
    send(down);
    EXPECT_EQ(menu.first(), 2);
    EXPECT_GE(menu.selected(), 2) << "the highlight stays on screen";

    const SDL_FRect up = l.arrowRect(-1);
    press({up.x + 4.f, up.y + 4.f});
    release({up.x + 4.f, up.y + 4.f});
    EXPECT_EQ(menu.first(), 1);
}

} // namespace
