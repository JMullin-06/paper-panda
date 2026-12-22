// Integration: wall slide and wall jump are part of the Jump Boots ability.
// Uses the wall-jump shaft in level 4 (solid columns at x = 768..800 and 896..928, floor at y = 768).
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"

#include <algorithm>

using namespace pp;
using test::kDt;

namespace {
const char* kLevel4 = "levels/bamboo_forest/level_04.tmj";
constexpr float kLeftWallFace = 800.f;  // right face of the left wall
}  // namespace

class WallMovement : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void start(bool jumpBoots) {
        Loadout loadout;
        loadout.abilities.doubleJump = jumpBoots;
        loadout.maxHealth = 1000;
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel4), data.player,
                                                 data.enemies, data.bosses, loadout, LevelRecord{});
        // Mid-air in the shaft, touching the left wall.
        session->player().teleportToFeet({kLeftWallFace + 11.f, 560.f});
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
