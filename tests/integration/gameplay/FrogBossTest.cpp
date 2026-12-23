// The shipped frog boss fighting on a real level floor (level 3's, which is flat).
#include "Headless.hpp"
#include "TestLevels.hpp"
#include "gameplay/Boss.hpp"
#include "world/Level.hpp"

#include <cmath>
#include <gtest/gtest.h>
#include <memory>
#include <vector>

namespace pp {
namespace {

constexpr SDL_FRect kArena{256.f, 288.f, 640.f, 352.f};
constexpr float kFloor = 640.f;

class FrogBoss : public test::HeadlessTest {
  protected:
    void SetUp() override {
        physics = std::make_unique<PhysicsWorld>();
        level = std::make_unique<Level>(
            *physics, renderer(), test::derivedLevel(dir, "levels/bamboo_forest/level_03.tmj", {}));
        boss = std::make_unique<Boss>(*db.find("frog_boss"), kArena, SDL_FPoint{720.f, kFloor});
    }
    void TearDown() override { // before the renderer (suite teardown)
        boss.reset();
        level.reset();
        physics.reset();
    }

    static SDL_FRect playerAt(float x) {
        return {x - 10.f, kFloor - 28.f, 20.f, 28.f};
    }
    float bossX() const {
        const SDL_FRect b = boss->hurtbox();
        return b.x + b.w * 0.5f;
    }
    void tick(float playerX) {
        boss->update(test::kDt, *level, playerAt(playerX));
    }

    // Runs until the boss is in `state`; false after 20 simulated seconds.
    bool runUntil(Boss::State state, float playerX) {
        for (int i = 0; i < 1200; ++i) {
            if (boss->state() == state)
                return true;
            tick(playerX);
        }
        return false;
    }
    // The next attack to be telegraphed, then finished.
    AttackType nextAttack(float playerX) {
        EXPECT_TRUE(runUntil(Boss::State::Telegraph, playerX));
        const AttackType type = boss->currentAttack()->type;
        EXPECT_TRUE(runUntil(Boss::State::Rest, playerX));
        return type;
    }
    void hit(int damage) {
        ASSERT_TRUE(boss->takeHit(Hit{damage, {}, nextAttackId++}));
    }

    test::TempDir dir;
    BossDatabase db = BossDatabase::load(test::assetPath("data/bosses.json"));
    std::unique_ptr<PhysicsWorld> physics;
    std::unique_ptr<Level> level;
    std::unique_ptr<Boss> boss;
    std::uint32_t nextAttackId = 1;
};

TEST_F(FrogBoss, FirstPhaseAlternatesTongueAndLeap) {
    boss->start();
    EXPECT_EQ(nextAttack(400.f), AttackType::Tongue);
    EXPECT_EQ(nextAttack(400.f), AttackType::Leap);
    EXPECT_EQ(nextAttack(400.f), AttackType::Tongue);
}

TEST_F(FrogBoss, LosingHealthAdvancesThePhaseAndRestartsItsPattern) {
    boss->start();
    ASSERT_TRUE(runUntil(Boss::State::Rest, 400.f));
    hit(90); // 150 / 240 is below 0.66
    EXPECT_EQ(boss->phase(), 1);
    EXPECT_EQ(boss->state(), Boss::State::Transition);
    EXPECT_EQ(nextAttack(400.f), AttackType::Leap);
    hit(80); // 70 / 240 is below 0.33
    EXPECT_EQ(boss->phase(), 2);
    EXPECT_EQ(nextAttack(400.f), AttackType::Tongue);
}

TEST_F(FrogBoss, TongueIsWarnedExtendsTowardThePlayerThenLeavesAnOpening) {
    boss->start();
    ASSERT_TRUE(runUntil(Boss::State::Telegraph, 400.f));
    int warning = 0;
    while (boss->state() == Boss::State::Telegraph) {
        EXPECT_FALSE(boss->tongueRect());
        tick(400.f);
        ++warning;
    }
    EXPECT_GE(static_cast<float>(warning) * test::kDt, 0.45f);

    float longest = 0.f;
    while (boss->state() == Boss::State::Active) {
        if (const auto t = boss->tongueRect()) {
            longest = std::max(longest, t->w);
            EXPECT_LT(t->x, bossX()); // the player is to the left
            EXPECT_GE(t->x, kArena.x);
        }
        tick(400.f);
    }
    EXPECT_NEAR(longest, 280.f, 1.f);
    EXPECT_EQ(boss->state(), Boss::State::Recover);
    EXPECT_FALSE(boss->tongueRect());
    EXPECT_TRUE(boss->takeHit(Hit{10, {}, 1}));
}

TEST_F(FrogBoss, TongueCanBeJumpedOrDucked) {
    boss->start();
    ASSERT_TRUE(runUntil(Boss::State::Active, 400.f));
    while (!boss->tongueRect())
        tick(400.f);
    const SDL_FRect t = *boss->tongueRect();
    EXPECT_LT(t.y + t.h, kFloor - 20.f); // clear of a crouching player (20 px tall)
    EXPECT_GT(t.y + t.h, kFloor - 28.f); // but not of a standing one
    EXPECT_GT(t.y, kFloor - 60.f);       // well under the ~100 px jump
}

TEST_F(FrogBoss, LeapLandsOnThePlayersSpotAndSendsOutAShockwave) {
    boss->start();
    nextAttack(400.f); // tongue
    ASSERT_TRUE(runUntil(Boss::State::Telegraph, 320.f));
    ASSERT_EQ(boss->currentAttack()->type, AttackType::Leap);
    boss->takeCues();
    ASSERT_TRUE(runUntil(Boss::State::Recover, 700.f)); // player has since moved away
    EXPECT_NEAR(bossX(), 320.f, 12.f);
    EXPECT_GE(boss->damageZones().size(), 3u); // body and two waves
    bool landed = false;
    for (const Boss::Cue& c : boss->takeCues())
        landed = landed || c.type == Boss::Cue::Type::Land;
    EXPECT_TRUE(landed);
}

TEST_F(FrogBoss, DyingOrResettingMidTongueRemovesTheTongue) {
    boss->start();
    ASSERT_TRUE(runUntil(Boss::State::Active, 400.f));
    tick(400.f);
    ASSERT_TRUE(boss->tongueRect());
    hit(1000);
    EXPECT_FALSE(boss->tongueRect());
    EXPECT_TRUE(boss->damageZones().empty());
    boss->reset();
    EXPECT_FALSE(boss->tongueRect());
    EXPECT_EQ(boss->currentAttack(), nullptr);
}

} // namespace
} // namespace pp
