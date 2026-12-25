// Integration: the boomerang flies straight in eight directions and comes directly back.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

#include <cmath>

using namespace pp;
using test::kDt;

class BoomerangFlight : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void open(bool sword = false) {
        for (SDL_Scancode k : {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN})
            keys.release(k);
        keys.endTick();
        // Level 3 has a long flat floor at y = 640.
        const auto map = test::derivedLevel(dir, "levels/bamboo_forest/level_03.tmj", {}, {"PlayerSpawn"});
        Loadout loadout;
        loadout.abilities.boomerang = loadout.abilities.doubleJump = true;
        loadout.abilities.sword = sword;
        session = std::make_unique<LevelSession>(renderer(), map, data.player, data.enemies, data.bosses, loadout,
                                                 LevelRecord{});
        wait(30);
    }
    void tick() {
        session->update(keys.input(), kDt);
        keys.endTick();
    }
    void wait(int ticks) {
        for (int i = 0; i < ticks; ++i) tick();
    }
    bool flying() const { return session->boomerang().active(); }
    SDL_FPoint boomerangPos() const {
        const SDL_FRect r = session->boomerang().hitbox();
        return {r.x + r.w * 0.5f, r.y + r.h * 0.5f};
    }
    SDL_FPoint playerPos() const {
        const SDL_FRect r = session->player().bounds();
        return {r.x + r.w * 0.5f, r.y + r.h * 0.5f};
    }
    void launch(SDL_Scancode arrow) {
        keys.press(arrow);
        for (int i = 0; i < 10 && !flying(); ++i) tick();
        keys.release(arrow);
        ASSERT_TRUE(flying());
    }
    // Ticks until it is back in hand; -1 if it never is.
    int ticksToCatch(int limit = 180) {
        for (int i = 1; i <= limit; ++i) {
            tick();
            if (!session->player().boomerangInFlight()) return i;
        }
        return -1;
    }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(BoomerangFlight, FliesStraightInEveryDirection) {
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            if (x == 0 && y == 0) continue;
            open();
            session->player().teleportToFeet({800.f, 320.f});  // open air
            if (x != 0) keys.press(x < 0 ? SDL_SCANCODE_LEFT : SDL_SCANCODE_RIGHT);
            if (y != 0) keys.press(y < 0 ? SDL_SCANCODE_UP : SDL_SCANCODE_DOWN);
            for (int i = 0; i < 10 && !flying(); ++i) tick();
            ASSERT_TRUE(flying()) << x << "," << y;
            const SDL_FPoint d = Aim{x, y}.direction();
            const SDL_FPoint start = boomerangPos();
            float farthest = 0.f;
            while (session->boomerang().phase() == Boomerang::Phase::Out) {
                const SDL_FPoint p = boomerangPos();
                EXPECT_NEAR((p.x - start.x) * d.y - (p.y - start.y) * d.x, 0.f, 0.5f) << x << "," << y;
                farthest = std::max(farthest, (p.x - start.x) * d.x + (p.y - start.y) * d.y);
                tick();
            }
            EXPECT_GT(farthest, 150.f) << x << "," << y;
            EXPECT_LT(farthest, 220.f) << x << "," << y;
        }
    }
}

TEST_F(BoomerangFlight, ComesStraightBackWithoutOrbiting) {
    open();
    launch(SDL_SCANCODE_RIGHT);
    while (session->boomerang().phase() == Boomerang::Phase::Out) tick();
    float last = 1e9f;
    int ticks = 0;
    while (flying() && ticks < 60) {
        const float dist = std::hypot(boomerangPos().x - playerPos().x, boomerangPos().y - playerPos().y);
        EXPECT_LT(dist, last);
        last = dist;
        tick();
        ++ticks;
    }
    EXPECT_FALSE(flying());
    EXPECT_LT(ticks, 30) << "half a second at most";
}

TEST_F(BoomerangFlight, IsCaughtWhileSprintingAway) {
    open();
    launch(SDL_SCANCODE_RIGHT);
    keys.press(SDL_SCANCODE_A);
    keys.press(SDL_SCANCODE_LSHIFT);
    const int t = ticksToCatch();
    EXPECT_GT(t, 0);
    EXPECT_LT(t, 90);
}

TEST_F(BoomerangFlight, IsCaughtDuringALongFall) {
    open();
    session->player().teleportToFeet({800.f, 80.f});
    tick();
    launch(SDL_SCANCODE_UP);
    const int t = ticksToCatch();
    EXPECT_GT(t, 0);
    EXPECT_LT(t, 90);
}

TEST_F(BoomerangFlight, IsCaughtWhileDoubleJumpingAway) {
    open();
    launch(SDL_SCANCODE_LEFT);
    keys.press(SDL_SCANCODE_D);
    keys.press(SDL_SCANCODE_SPACE);
    wait(15);
    keys.release(SDL_SCANCODE_SPACE);
    tick();
    keys.press(SDL_SCANCODE_SPACE);
    const int t = ticksToCatch();
    EXPECT_GT(t, 0);
    EXPECT_LT(t, 90);
}

TEST_F(BoomerangFlight, TwoArrowsAFewTicksApartThrowADiagonal) {
    open();
    session->player().teleportToFeet({800.f, 320.f});
    keys.press(SDL_SCANCODE_RIGHT);
    tick();
    keys.release(SDL_SCANCODE_RIGHT);
    keys.press(SDL_SCANCODE_UP);
    wait(6);
    const SDL_FPoint a = boomerangPos();
    tick();
    const SDL_FPoint b = boomerangPos();
    EXPECT_GT(b.x, a.x);
    EXPECT_LT(b.y, a.y);
}

TEST_F(BoomerangFlight, ArrowsSwingInsteadWhileTheSwordIsInHand) {
    open(/*sword=*/true);
    keys.press(SDL_SCANCODE_RIGHT);
    wait(8);
    EXPECT_FALSE(flying());
    EXPECT_TRUE(session->player().attacking());
}

TEST_F(BoomerangFlight, BothLegsPushAwayFromTheThrower) {
    open();
    session->player().teleportToFeet({800.f, 320.f});
    launch(SDL_SCANCODE_RIGHT);
    EXPECT_GT(session->boomerang().currentHit().knockback.x, 0.f);
    while (session->boomerang().phase() == Boomerang::Phase::Out) tick();
    tick();
    ASSERT_EQ(session->boomerang().phase(), Boomerang::Phase::Return);
    const Hit back = session->boomerang().currentHit();
    EXPECT_GT(back.knockback.x, 0.f) << "still away from the panda, not towards it";
    EXPECT_LT(back.travelX, 0.f) << "shields still see it coming from the far side";
}
