// System: every main screen can be captured as a PNG.
//
// Set PP_SCREENSHOT_DIR to an absolute path to keep the images for review; otherwise they
// go to a temporary directory and are only checked.
#include "GameTestAccess.hpp"

#include <cstdlib>
#include <set>
#include <stb_image.h>

using namespace pp;
using State = GameTestAccess::State;

namespace {

// Number of different colours, or 0 if the file is not a 640x360 image.
std::size_t coloursIn(const std::filesystem::path& png) {
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load(png.string().c_str(), &w, &h, &comp, 4);
    if (!px)
        return 0;
    std::set<Uint32> colours;
    if (w == 640 && h == 360) {
        for (int i = 0; i < w * h * 4; i += 4)
            colours.insert(Uint32{px[i]} << 16 | Uint32{px[i + 1]} << 8 | Uint32{px[i + 2]});
    }
    stbi_image_free(px);
    return colours.size();
}

} // namespace

TEST(Screenshots, EveryMainScreenIsCaptured) {
    test::TempDir dir;
    const char* wanted = std::getenv("PP_SCREENSHOT_DIR");
    const std::filesystem::path out = wanted ? std::filesystem::path(wanted) : dir / "shots";
    std::filesystem::create_directories(out);

    GameTestAccess g{dir / "save.json"};
    g.progress().addRelic("jade_charm");
    const auto shot = [&](const char* name) {
        g.skipAnimation(); // past any fade
        const auto path = out / (std::string(name) + ".png");
        g.screenshot(path);
        EXPECT_GT(coloursIn(path), 3u) << name;
    };

    shot("hub");
    g.screenshotHubMap(out / "hub_map.png");
    for (const auto& [place, name] : {std::pair{"colosseum", "colosseum"},
                                      {"shop", "item_shop"},
                                      {"ancient", "ancient_shrine"},
                                      {"boat", "map"}}) {
        g.visit(place);
        shot(name);
        g.key(SDL_SCANCODE_ESCAPE);
        ASSERT_EQ(g.state(), State::Hub) << place;
    }
    g.openMenu();
    shot("pause");
    for (const auto& [row, name] :
         {std::pair{"Inventory", "inventory"}, {"Settings", "settings"}}) {
        g.click(row);
        shot(name);
        g.key(SDL_SCANCODE_ESCAPE);
    }
    g.key(SDL_SCANCODE_ESCAPE);
    g.visit("boat");
    g.key(SDL_SCANCODE_RETURN);
    ASSERT_EQ(g.state(), State::LevelSelect);
    shot("level_select");
    g.key(SDL_SCANCODE_RETURN);
    ASSERT_TRUE(g.inLevel());
    shot("level");
}

TEST(Screenshots, ThePngHoldsExactlyWhatWasDrawn) {
    test::TempDir dir;
    ASSERT_TRUE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("shot", 640, 360, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr);
    {
        Renderer r(window, 640, 360);
        // Wider than one 64 KiB stored block, so the block splitting is exercised too.
        test::saveScreenshot(
            window, 200, 100,
            [&] {
                r.beginFrame({10, 20, 30, 255});
                r.fillRect({150.f, 60.f, 10.f, 10.f}, {200, 100, 50, 255}, Camera{200.f, 100.f});
                r.endFrame();
            },
            dir / "a.png");
    }
    SDL_DestroyWindow(window);

    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load((dir / "a.png").string().c_str(), &w, &h, &comp, 4);
    ASSERT_NE(px, nullptr) << stbi_failure_reason();
    EXPECT_EQ(w, 200);
    EXPECT_EQ(h, 100);
    const auto at = [&](int x, int y) {
        const unsigned char* p = px + (y * w + x) * 4;
        return std::vector<int>{p[0], p[1], p[2], p[3]};
    };
    EXPECT_EQ(at(0, 0), (std::vector<int>{10, 20, 30, 255}));
    EXPECT_EQ(at(155, 65), (std::vector<int>{200, 100, 50, 255}));
    stbi_image_free(px);
}
