// System: the developer keys work in Debug builds and do nothing in other builds.
#include "GameTestAccess.hpp"

using namespace pp;

namespace {
#ifdef PP_DEV_TOOLS
constexpr bool kDevTools = true;
#else
constexpr bool kDevTools = false;
#endif
} // namespace

TEST(DeveloperTools, TheDebugKeysOnlyWorkInDebugBuilds) {
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
    g.key(SDL_SCANCODE_F7);
    EXPECT_EQ(g.progress().debugUnlockAll, kDevTools);
    g.key(SDL_SCANCODE_F1);
    EXPECT_EQ(g.debugOverlay(), kDevTools);
}
