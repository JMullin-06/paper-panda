// Integration: ScriptedInput -> InputManager -> LevelSession -> Player -> Box2D -> Level collision.
// Everything runs at the game's fixed 1/60 s step; no sleeps, no wall-clock time.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "PhysicsAssert.hpp"

using namespace pp;
using test::kDt;

namespace {
const char* kLevel1 = "levels/bamboo_forest/level_01.tmj";
}

class PlayerInLevel : public test::HeadlessTest {
  protected:
    void SetUp() override { session = makeSession(); }
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    std::unique_ptr<LevelSession> makeSession() {
        return std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel1), data.player, data.enemies,
                                              data.bosses, Loadout{}, LevelRecord{});
    }
    // One game-loop iteration: update the session, then clear input edges (as Game::run does).
    LevelSession::Event tick() {
        const auto ev = session->update(keys.input(), kDt);
        keys.endTick();
        return ev;
    }
    void ticks(int n) {
        for (int i = 0; i < n; ++i) tick();
    }

    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(PlayerInLevel, SpawnsAliveAtFullHealthAtTheLevelSpawnPoint) {
    const Player& p = session->player();
    EXPECT_FALSE(p.dead());
    EXPECT_EQ(p.health(), p.maxHealth());
    EXPECT_NEAR(p.feet().x, session->level().spawnFeet().x, 1.0f);
}

TEST_F(PlayerInLevel, SettlesOnTheGroundAndStaysThereWhenIdle) {
    ticks(120);  // 2 simulated seconds
    EXPECT_TRUE(session->player().grounded());
    const SDL_FPoint rest = session->player().feet();
    ticks(60);
    EXPECT_NEAR(session->player().feet().y, rest.y, 0.01f) << "idle player must not drift vertically";
    EXPECT_NEAR(session->player().feet().x, rest.x, 0.01f) << "idle player must not drift horizontally";
    EXPECT_NEAR(session->player().velocity().x, 0.f, 0.01f);
}

TEST_F(PlayerInLevel, IdlePlayerIsNeverEmbeddedInSolidTiles) {
    ticks(120);
    EXPECT_FALSE(test::embeddedInSolid(session->level(), session->player().bounds()));
}

TEST_F(PlayerInLevel, HoldingRightMovesRightAndReleasingStopsHorizontalMotion) {
    ticks(60);
    const float x0 = session->player().feet().x;
    keys.press(SDL_SCANCODE_D);
    ticks(30);
    const float x1 = session->player().feet().x;
    EXPECT_GT(x1, x0 + 10.f) << "half a second of right should move noticeably";
    EXPECT_GT(session->player().velocity().x, 0.f);

    keys.release(SDL_SCANCODE_D);
    ticks(60);
    EXPECT_NEAR(session->player().velocity().x, 0.f, 1.0f) << "friction/deceleration must stop the player";
}

TEST_F(PlayerInLevel, HoldingLeftMovesLeft) {
    ticks(60);
    const float x0 = session->player().feet().x;
    keys.press(SDL_SCANCODE_A);
    ticks(20);
    EXPECT_LT(session->player().feet().x, x0 - 5.f);
}

TEST_F(PlayerInLevel, JumpLeavesTheGroundThenLandsAgain) {
    ticks(60);
    ASSERT_TRUE(session->player().grounded());
    const float groundY = session->player().feet().y;

    keys.press(SDL_SCANCODE_SPACE);
    float highest = groundY;
    bool wasAirborne = false;
    for (int i = 0; i < 20; ++i) {
        tick();
        highest = std::min(highest, session->player().feet().y);  // y grows downward
        wasAirborne = wasAirborne || !session->player().grounded();
    }
    keys.release(SDL_SCANCODE_SPACE);
    EXPECT_TRUE(wasAirborne);
    EXPECT_LT(highest, groundY - 20.f) << "a jump should clear at least 20px";

    ticks(180);  // 3 s is more than enough to fall back
    EXPECT_TRUE(session->player().grounded());
    EXPECT_NEAR(session->player().feet().y, groundY, 1.0f) << "should land on the same floor";
}

TEST_F(PlayerInLevel, PressAndHoldIsNotARepeatedJump) {
    // Holding Space must not chain-jump: only the press edge starts a jump.
    ticks(60);
    keys.press(SDL_SCANCODE_SPACE);
    int leftGround = 0;
    bool prevGrounded = true;
    for (int i = 0; i < 240; ++i) {  // hold for 4 s
        tick();
        const bool g = session->player().grounded();
        if (prevGrounded && !g) ++leftGround;
        prevGrounded = g;
    }
    EXPECT_EQ(leftGround, 1) << "a held jump button must produce exactly one jump";
}

// Characterised on this project: sprinting into a wall makes the body penetrate it by up to
// ~2.3 px for a few ticks (Box2D soft contact), then it is pushed flush. The properties that
// matter, and that this test enforces:
//   1. penetration is bounded by one tick of travel at sprint speed (no tunnelling),
//   2. the body never leaves the map, and
//   3. it is fully resolved (flush, not embedded) shortly after contact.
TEST_F(PlayerInLevel, SprintingIntoTheLeftWallPenetratesLessThanOneTickOfTravelAndSettlesFlush) {
    const float maxStepPx = data.player.movement.sprintSpeed * kDt;  // 4 px at the shipped tuning
    keys.press(SDL_SCANCODE_A);
    keys.press(SDL_SCANCODE_LSHIFT);
    float deepest = 0.f;
    for (int i = 0; i < 600; ++i) {
        tick();
        deepest = std::max(deepest, test::penetrationDepth(session->level(), session->player().bounds()));
        ASSERT_GE(session->player().bounds().x, -0.5f) << "left the map at tick " << i;
        if (i >= 120) {
            ASSERT_FALSE(test::embeddedInSolid(session->level(), session->player().bounds()))
                << "still embedded " << i << " ticks in";
        }
    }
    EXPECT_LE(deepest, maxStepPx) << "penetration exceeded one tick of sprint travel: likely tunnelling";
    EXPECT_NEAR(session->player().bounds().x, session->level().tileW(), 0.5f)
        << "should end flush against the first solid column";
}

TEST_F(PlayerInLevel, ScriptedRunIsBitForBitDeterministic) {
    // Two independent sessions fed the same inputs must end in exactly the same state.
    auto run = [&](LevelSession& s) {
        test::ScriptedInput in;
        for (int i = 0; i < 480; ++i) {
            if (i == 30) in.press(SDL_SCANCODE_D);
            if (i == 60) in.press(SDL_SCANCODE_SPACE);
            if (i == 75) in.release(SDL_SCANCODE_SPACE);
            if (i == 200) in.release(SDL_SCANCODE_D);
            if (i == 220) in.press(SDL_SCANCODE_A);
            s.update(in.input(), kDt);
            in.endTick();
        }
        return std::pair{s.player().feet(), s.player().velocity()};
    };
    auto other = makeSession();
    const auto a = run(*session);
    const auto b = run(*other);
    EXPECT_EQ(a.first.x, b.first.x);
    EXPECT_EQ(a.first.y, b.first.y);
    EXPECT_EQ(a.second.x, b.second.x);
    EXPECT_EQ(a.second.y, b.second.y);
    other.reset();
}

TEST_F(PlayerInLevel, QuietIdleTicksReportNoGameEvents) {
    for (int i = 0; i < 120; ++i) EXPECT_EQ(tick(), LevelSession::Event::None) << "tick " << i;
}
