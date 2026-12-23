// Integration: wall slide and wall jump are part of the Jump Boots ability.
// Built on a flat floor (feet y = 640) with a tall wall at tile column 10 (its right face is at x = 352).
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

#include <algorithm>

using namespace pp;
using test::kDt;

namespace {
constexpr float kWallFace = 352.f;  // right face of the wall in tile column 10
}  // namespace

class WallMovement : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void start(bool jumpBoots) {
        Loadout loadout;
        loadout.abilities.doubleJump = jumpBoots;
        loadout.maxHealth = 1000;
        const auto map = test::derivedLevel(dir, "levels/bamboo_forest/level_03.tmj", {},
                                            {"PlayerSpawn", "LevelExit"}, {{10, 4, 10, 19}});
        session = std::make_unique<LevelSession>(renderer(), map, data.player, data.enemies, data.bosses,
                                                 loadout, LevelRecord{});
        // Mid-air beside the wall, touching it.
        session->player().teleportToFeet({kWallFace + 11.f, 400.f});
    }
    void tick() {
        session->update(keys.input(), kDt);
        keys.endTick();
    }
    void ticks(int n) {
        for (int i = 0; i < n; ++i) tick();
    }

    // Holds left into the wall while falling; returns the fastest downward speed seen.
    float fastestFallAlongWall() {
        keys.press(SDL_SCANCODE_A);
        float fastest = 0.f;
        for (int i = 0; i < 40; ++i) {
            tick();
            fastest = std::max(fastest, session->player().velocity().y);
        }
        return fastest;
    }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(WallMovement, JumpBootsLetThePlayerSlideDownAWall) {
    start(true);
    EXPECT_LE(fastestFallAlongWall(), data.player.movement.wallSlideSpeed + 5.f);
}

TEST_F(WallMovement, WithoutJumpBootsThePlayerFallsFreelyPastTheWall) {
    start(false);
    EXPECT_GT(fastestFallAlongWall(), data.player.movement.wallSlideSpeed * 2.f);
}

TEST_F(WallMovement, JumpBootsLetThePlayerKickOffAWall) {
    start(true);
    keys.press(SDL_SCANCODE_A);
    ticks(10);  // touching the wall and sliding
    keys.press(SDL_SCANCODE_SPACE);
    tick();
    const SDL_FPoint v = session->player().velocity();
    EXPECT_LT(v.y, -100.f) << "wall jump goes up";
    EXPECT_GT(v.x, 50.f) << "and away from the wall (the wall is on the left)";
}

TEST_F(WallMovement, WithoutJumpBootsAMidairJumpPressDoesNothing) {
    start(false);
    keys.press(SDL_SCANCODE_A);
    ticks(10);
    const float before = session->player().velocity().y;
    keys.press(SDL_SCANCODE_SPACE);
    tick();
    EXPECT_GE(session->player().velocity().y, before) << "no wall jump, no air jump";
}
