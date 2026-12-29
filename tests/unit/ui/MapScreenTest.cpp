#include "ui/screens/MapScreen.hpp"

#include "TestSupport.hpp"
#include "ui/Navigator.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <set>
#include <vector>

using namespace pp;

namespace {
// Level files are looked up from the game's folder, so stand there while a test runs.
struct InGameFolder {
    std::filesystem::path before = std::filesystem::current_path();
    InGameFolder() {
        std::filesystem::current_path(test::assetPath("").parent_path().parent_path());
    }
    ~InGameFolder() {
        std::filesystem::current_path(before);
    }
};

struct Map {
    InGameFolder folder;
    WorldDatabase db = WorldDatabase::load(test::assetPath("data/worlds.json"));
    ProgressState progress;
    std::vector<SDL_FRect> areas = screens::mapHitRects(db);
    MenuList menu;
    Navigator nav;
    Map() {
        menu.setItems(screens::mapItems(db, progress));
    }
    NavResult press(bool NavKeys::*key) {
        NavKeys keys;
        keys.*key = true;
        return nav.updateSpatial(menu, areas, keys, Pointer{});
    }
};
} // namespace

TEST(MapScreen, HasEightIslandsAndABackButtonThatDoNotOverlapAndStayOnScreen) {
    Map m;
    ASSERT_EQ(m.areas.size(), 9u);
    ASSERT_EQ(m.menu.items().size(), 9u);
    for (std::size_t i = 0; i < m.areas.size(); ++i) {
        const SDL_FRect& a = m.areas[i];
        EXPECT_TRUE(a.x >= 0 && a.y >= 0 && a.x + a.w <= 640 && a.y + a.h <= 360) << i;
        for (std::size_t j = i + 1; j < m.areas.size(); ++j)
            EXPECT_FALSE(SDL_HasRectIntersectionFloat(&a, &m.areas[j])) << i << " and " << j;
    }
}

TEST(MapScreen, ArrowsAloneReachEveryIslandAndBack) {
    Map m;
    std::set<int> seen{0};
    std::vector<int> todo{0};
    while (!todo.empty()) {
        const int from = todo.back();
        todo.pop_back();
        for (auto key : {&NavKeys::up, &NavKeys::down, &NavKeys::left, &NavKeys::right}) {
            m.menu.select(from);
            m.press(key);
            if (seen.insert(m.menu.selected()).second) todo.push_back(m.menu.selected());
        }
    }
    EXPECT_EQ(seen.size(), m.areas.size());
}

TEST(MapScreen, OnlyUnlockedIslandsWithLevelsCanBeEntered) {
    Map m;
    m.menu.select(1);
    const NavResult locked = m.press(&NavKeys::confirm);
    EXPECT_TRUE(locked.blocked);
    EXPECT_FALSE(locked.activated);
    EXPECT_EQ(m.menu.items()[1].status, "MAP PIECE REQUIRED");
    m.progress.addMapPiece("map_sunken_temple");
    m.menu.setItems(screens::mapItems(m.db, m.progress), 1);
    EXPECT_EQ(m.menu.items()[1].status, "COMING SOON") << "open, but it has no level files yet";
    EXPECT_FALSE(m.menu.items()[1].enabled);
}

TEST(MapScreen, AClickNeedsPressAndReleaseOnTheSameIsland) {
    Map m;
    const auto mid = [&](int i) {
        const SDL_FRect& a = m.areas[static_cast<std::size_t>(i)];
        return SDL_FPoint{a.x + a.w * 0.5f, a.y + a.h * 0.5f};
    };
    const auto click = [&](SDL_FPoint down, SDL_FPoint up) {
        Pointer p;
        p.pressed = p.released = true;
        p.pressX = down.x;
        p.pressY = down.y;
        p.releaseX = up.x;
        p.releaseY = up.y;
        return m.nav.updateSpatial(m.menu, m.areas, NavKeys{}, p);
    };
    EXPECT_FALSE(click(mid(0), mid(8)).activated) << "dragged off";
    EXPECT_TRUE(click(mid(0), mid(0)).activated);
    EXPECT_TRUE(click(mid(8), mid(8)).activated);
}

TEST(MapScreen, ThePiecesRingTheHubAndNeverShareACell) {
    Map m;
    std::set<std::pair<int, int>> cells;
    for (const WorldDef& w : m.db.worlds()) {
        EXPECT_TRUE(w.mapCol >= 0 && w.mapCol <= 2 && w.mapRow >= 0 && w.mapRow <= 2) << w.id;
        EXPECT_FALSE(w.mapCol == 1 && w.mapRow == 1) << w.id << " covers the HUB";
        cells.insert({w.mapCol, w.mapRow});
    }
    EXPECT_EQ(cells.size(), 8u);
    EXPECT_EQ(m.db.worlds()[0].mapCol, 0) << "island 1 lies west, off the port";
    EXPECT_EQ(m.db.worlds()[0].mapRow, 1);
}

TEST(MapScreen, EachPieceRestoresItsOwnIsland) {
    using screens::IslandState;
    Map m;
    for (std::size_t found = 0; found <= 8; ++found) {
        for (std::size_t i = 0; i < 8; ++i) {
            // The first island is always open, so it is sketched even without its piece.
            const IslandState expected = i < found ? IslandState::Restored
                                         : i == 0  ? IslandState::Sketched
                                                   : IslandState::Missing;
            EXPECT_EQ(screens::islandState(m.db, m.progress, i), expected) << found << ' ' << i;
        }
        EXPECT_EQ(screens::mapTitle(m.db, m.progress),
                  "Adventure Map - (" + std::to_string(found) + "/8 Pieces Found)");
        if (found < 8) m.progress.addMapPiece(m.db.worlds()[found].mapPiece);
    }
}
