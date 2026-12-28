// The shipped landmark art: sized to its footprint, each building facing the middle of town,
// and never hiding the panda behind it.
#include "Headless.hpp"
#include "TestSupport.hpp"
#include "hub/HubSession.hpp"
#include "world/TiledMap.hpp"

#include <cmath>
#include <gtest/gtest.h>
#include <memory>
#include <stb_image.h>
#include <string>
#include <vector>

namespace pp::hub {
namespace {

constexpr const char* kNames[] = {"colosseum", "shop", "ancient", "boat", "monument"};

struct Image {
    int w = 0, h = 0;
    std::vector<unsigned char> rgba;
    bool opaque(int x, int y) const {
        return rgba[static_cast<std::size_t>(y * w + x) * 4 + 3] != 0;
    }
    // Where the pixels of exactly this colour are, on average.
    SDL_FPoint middleOf(int r, int g, int b) const {
        float sx = 0.f, sy = 0.f, n = 0.f;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const unsigned char* p = &rgba[static_cast<std::size_t>(y * w + x) * 4];
                if (p[0] == r && p[1] == g && p[2] == b && p[3] == 255) {
                    sx += static_cast<float>(x), sy += static_cast<float>(y), ++n;
                }
            }
        EXPECT_GT(n, 0.f) << "colour not in the picture";
        return {sx / std::max(n, 1.f), sy / std::max(n, 1.f)};
    }
};

Image load(const std::string& name) {
    Image out;
    int comp = 0;
    const auto path = test::assetPath("sprites/hub/" + name + ".png");
    unsigned char* px = stbi_load(path.string().c_str(), &out.w, &out.h, &comp, 4);
    EXPECT_NE(px, nullptr) << path;
    if (px) {
        out.rgba.assign(px, px + out.w * out.h * 4);
        stbi_image_free(px);
    }
    return out;
}

class HubArt : public test::HeadlessTest {
  protected:
    void SetUp() override {
        std::filesystem::current_path(test::assetPath("").parent_path().parent_path());
        hub = std::make_unique<HubSession>(renderer(), "assets/hub/hub.tmj");
    }
    void TearDown() override {
        hub.reset(); // before the renderer
    }
    std::unique_ptr<HubSession> hub;
};

TEST_F(HubArt, EachPictureFitsItsFootprint) {
    for (const char* name : kNames) {
        const SDL_FRect base = *hub->landmark(name);
        const SDL_FRect art = *hub->artRect(name);
        EXPECT_GE(art.w, base.w) << name;
        EXPECT_LE(art.w, base.w + 32.f) << name;
        EXPECT_GE(art.h, base.h) << name;
        EXPECT_FLOAT_EQ(art.x + art.w * 0.5f, base.x + base.w * 0.5f) << name;
        EXPECT_FLOAT_EQ(art.y + art.h, base.y + base.h) << name;
        const Image image = load(name);
        EXPECT_EQ(image.w, static_cast<int>(art.w)) << name;
        EXPECT_EQ(image.h, static_cast<int>(art.h)) << name;
    }
}

TEST_F(HubArt, TheColosseumIsByFarTheBiggestPicture) {
    const auto area = [&](const char* name) {
        const SDL_FRect a = *hub->artRect(name);
        return a.w * a.h;
    };
    for (const char* other : {"shop", "ancient", "boat", "monument"})
        EXPECT_GT(area("colosseum"), 2.5f * area(other)) << other;
}

TEST_F(HubArt, EveryBuildingFacesTheMiddleOfTown) {
    const TiledMap map = TiledMap::load(test::assetPath("hub/hub.tmj"));
    const SDL_FRect m = *hub->landmark("monument");
    int checked = 0;
    for (const TiledObject& o : map.objects) {
        const std::string faces = o.properties.getString("faces");
        if (faces.empty() || o.type != "Landmark")
            continue;
        ++checked;
        const float dx = m.x + m.w * 0.5f - (o.bounds.x + o.bounds.w * 0.5f);
        const float dy = m.y + m.h * 0.5f - (o.bounds.y + o.bounds.h * 0.5f);
        const std::string towards =
            std::abs(dx) > std::abs(dy) ? (dx > 0 ? "east" : "west") : (dy > 0 ? "south" : "north");
        EXPECT_EQ(faces, towards) << o.name;
    }
    EXPECT_EQ(checked, 4);
}

// The metadata above is only worth something if the pictures agree with it.
TEST_F(HubArt, TheShopDoorIsOnItsWesternSide) {
    const Image shop = load("shop");
    EXPECT_LT(shop.middleOf(58, 36, 44).x, static_cast<float>(shop.w) * 0.35f);
}

TEST_F(HubArt, TheColosseumGateIsInTheMiddleOfItsSouthFace) {
    const Image colosseum = load("colosseum");
    const SDL_FPoint gate = colosseum.middleOf(58, 36, 44);
    EXPECT_NEAR(gate.x, static_cast<float>(colosseum.w) * 0.5f, 4.f);
    EXPECT_GT(gate.y, static_cast<float>(colosseum.h) * 0.7f);
}

TEST_F(HubArt, TheShrineIsOpenAtItsNorthAndWalledAtItsSouth) {
    const Image shrine = load("ancient");
    const int middle = shrine.w / 2;
    // Between the gate posts, under the lintel, you can see straight through.
    EXPECT_FALSE(shrine.opaque(middle - 24, shrine.h - 108));
    EXPECT_TRUE(shrine.opaque(56, shrine.h - 108)) << "gate post";
    // The southern wall runs unbroken from corner to corner.
    for (int x = 8; x < 168; ++x)
        EXPECT_TRUE(shrine.opaque(x, shrine.h - 12)) << x;
}

TEST_F(HubArt, ABuildingCoversOnlyAPandaBehindIt) {
    for (const char* name : {"colosseum", "shop", "ancient", "monument"}) {
        const SDL_FRect a = *hub->landmark(name);
        const float cx = a.x + a.w * 0.5f, cy = a.y + a.h * 0.5f;
        const float south = a.y + a.h + TopDownWalker::kDepth;
        const auto side = TopDownWalker::kHalfWidth + 1.f;
        for (const SDL_FPoint p : {SDL_FPoint{cx, south}, SDL_FPoint{a.x - side, cy},
                                   SDL_FPoint{a.x + a.w + side, cy}}) {
            EXPECT_FALSE(HubSession::drawnOverPanda(p, a)) << name;
            hub->walker().teleport(p);
            EXPECT_EQ(hub->landmarkAlpha(name), 255) << name;
        }
        const SDL_FPoint north{cx, a.y - 2.f};
        EXPECT_TRUE(HubSession::drawnOverPanda(north, a)) << name;
        hub->walker().teleport(north);
        EXPECT_EQ(hub->landmarkAlpha(name), HubSession::kSeeThrough) << name;
    }
}

TEST_F(HubArt, NothingIsSeeThroughAtTheSpawn) {
    for (const char* name : kNames)
        EXPECT_EQ(hub->landmarkAlpha(name), 255) << name;
}

TEST_F(HubArt, ABuildingFarBelowThePandaStaysSolid) {
    hub->walker().teleport({600.f, 90.f}); // north of everything, nowhere near the shrine
    EXPECT_EQ(hub->landmarkAlpha("ancient"), 255);
}

} // namespace
} // namespace pp::hub
