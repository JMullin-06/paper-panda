// Integration: arrow keys swing the sword in eight directions.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

#include <cmath>
#include <optional>

using namespace pp;
using test::kDt;

class DirectionalSword : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void open(const std::vector<nlohmann::json>& extra = {}) {
        // Nothing stays held from an earlier scenario in the same test.
        for (SDL_Scancode k : {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN}) keys.release(k);
        keys.endTick();
        // Level 3 has a long flat floor at y = 640.
        const auto map = test::derivedLevel(dir, "levels/bamboo_forest/level_03.tmj", extra, {"PlayerSpawn"});
        Loadout loadout;
        loadout.abilities.sword = loadout.abilities.boomerang = true;
        session = std::make_unique<LevelSession>(renderer(), map, data.player, data.enemies, data.bosses, loadout,
                                                 LevelRecord{});
        wait(30);
    }
    const Player& player() const { return session->player(); }
    void tick() {
        session->update(keys.input(), kDt);
        keys.endTick();
    }
    void wait(int ticks) {
        for (int i = 0; i < ticks; ++i) tick();
    }
    static SDL_Scancode keyX(int x) { return x < 0 ? SDL_SCANCODE_LEFT : SDL_SCANCODE_RIGHT; }
    static SDL_Scancode keyY(int y) { return y < 0 ? SDL_SCANCODE_UP : SDL_SCANCODE_DOWN; }
    void press(Aim a) {
        if (a.x != 0) keys.press(keyX(a.x));
        if (a.y != 0) keys.press(keyY(a.y));
    }
    void release(Aim a) {
        if (a.x != 0) keys.release(keyX(a.x));
        if (a.y != 0) keys.release(keyY(a.y));
    }
    // Runs until the hitbox is live (or gives up).
    std::optional<SwordStrike> nextStrike(int limit = 30) {
        for (int i = 0; i < limit; ++i) {
            if (const auto s = player().activeStrike()) return s;
            tick();
        }
        return std::nullopt;
    }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(DirectionalSword, EveryDirectionStrikesThatWayWithTheSameReach) {
    std::optional<float> reach;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            if (x == 0 && y == 0) continue;
            open();
            press({x, y});
            const auto s = nextStrike();
            ASSERT_TRUE(s) << x << "," << y;
            EXPECT_EQ(s->dir, (Aim{x, y}));
            EXPECT_NEAR(s->area.dir.x, Aim({x, y}).direction().x, 1e-5f);
            EXPECT_NEAR(s->area.dir.y, Aim({x, y}).direction().y, 1e-5f);
            if (!reach) reach = s->area.to;
            EXPECT_FLOAT_EQ(s->area.to, *reach) << x << "," << y;
            release({x, y});
        }
    }
}

TEST_F(DirectionalSword, ASecondArrowDuringTheWindupMakesADiagonalButNotAfter) {
    open();
    press({1, 0});
    tick();
    release({1, 0});  // quick taps, two ticks apart
    tick();
    press({0, -1});
    auto s = nextStrike();
    ASSERT_TRUE(s);
    EXPECT_EQ(s->dir, (Aim{1, -1}));

    open();
    press({1, 0});
    ASSERT_TRUE(nextStrike());
    press({0, -1});  // too late: this queues the next swing instead
    tick();
    s = player().activeStrike();
    ASSERT_TRUE(s);
    EXPECT_EQ(s->dir, (Aim{1, 0}));
}

TEST_F(DirectionalSword, KnockbackFollowsTheStrike) {
    open();
    press({-1, -1});
    auto s = nextStrike();
    ASSERT_TRUE(s);
    EXPECT_LT(s->hit.knockback.x, 0.f);
    EXPECT_FLOAT_EQ(s->hit.knockback.x, s->hit.knockback.y);

    open();
    press({1, 0});
    s = nextStrike();
    ASSERT_TRUE(s);
    EXPECT_FLOAT_EQ(s->hit.knockback.x, data.player.sword.steps[0].knockback.x);
    EXPECT_FLOAT_EQ(s->hit.knockback.y, data.player.sword.steps[0].knockback.y);
}

TEST_F(DirectionalSword, HoldingAnArrowSwingsOnlyOnce) {
    open();
    press({1, 0});
    wait(90);
    EXPECT_FALSE(player().attacking());
}

TEST_F(DirectionalSword, ArrowsDoNothingWhileTheBoomerangIsInHandButABoundAttackKeyStillSwings) {
    open();
    keys.press(SDL_SCANCODE_2);
    tick();
    press({1, 0});
    wait(2);
    EXPECT_FALSE(player().attacking());
    keys.manager().setBindings(Action::SwordAttack, {Binding::key(SDL_SCANCODE_J)});
    keys.press(SDL_SCANCODE_J);
    tick();
    EXPECT_TRUE(player().attacking());
}

TEST_F(DirectionalSword, ADiagonalDownStrikeInTheAirBouncesOffSpikes) {
    open({test::tiledObject(50, "Hazard", 0, 624, 2000, 16, {{"damage", 1}})});
    session->player().teleportToFeet({400.f, 590.f});
    tick();
    press({1, 1});
    float vy = 0.f;
    for (int i = 0; i < 20; ++i) {
        tick();
        vy = std::min(vy, player().velocity().y);
    }
    EXPECT_LT(vy, -200.f) << "bounced upward";
}

TEST(StrikeAreaTest, ADiagonalDoesNotReachIntoTheCornersOfItsBounds) {
    const float k = std::sqrt(0.5f);
    const StrikeArea a{{0.f, 0.f}, {k, -k}, 10.f, 48.f, 15.f};
    EXPECT_TRUE(a.overlaps({20.f, -30.f, 10.f, 10.f})) << "along the diagonal";
    const SDL_FRect b = a.bounds();
    EXPECT_FALSE(a.overlaps({b.x + b.w - 3.f, b.y + b.h - 3.f, 3.f, 3.f})) << "the empty corner";
}
