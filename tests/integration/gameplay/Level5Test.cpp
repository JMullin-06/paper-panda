// Integration: Level 5 combines every Island 1 skill and ends at the Frog Boss. A scripted player
// runs the whole route. Enemies are left out of the route tests so they check the geometry alone.
#include "world/LevelSession.hpp"
#include "world/TiledMap.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

#include <cmath>
#include <map>

using namespace pp;
using test::kDt;

namespace {
const char* kLevel5 = "levels/bamboo_forest/level_05.tmj";
constexpr float kFloorY = 640.f;
}  // namespace

TEST(Level5Layout, CombinesEverySkillAndEndsAtTheFrogBoss) {
    const TiledMap map = TiledMap::load(test::assetPath(kLevel5));
    std::map<std::string, int> count;
    float lastCheckpoint = 0.f, arenaX = 0.f;
    for (const TiledObject& o : map.objects) {
        ++count[o.type];
        if (o.type == "Checkpoint") lastCheckpoint = std::max(lastCheckpoint, o.bounds.x);
        if (o.type == "BossArena") arenaX = o.bounds.x;
        if (o.type == "Boss") {
            EXPECT_EQ(o.properties.getString("boss"), "frog_boss");
        }
    }
    EXPECT_EQ(count["AbilityPickup"], 0) << "every ability comes from an earlier level";
    EXPECT_EQ(count["Boss"], 1);
    EXPECT_EQ(count["Switch"], 2);
    EXPECT_EQ(count["Gate"], 2);
    EXPECT_GE(count["Enemy"], 5);
    EXPECT_GE(count["Checkpoint"], 4);
    EXPECT_LT(lastCheckpoint, arenaX) << "the last checkpoint is just outside the arena";
    EXPECT_GT(lastCheckpoint, arenaX - 8 * 32.f);
}

class Level5Route : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void open() {
        const auto map = test::derivedLevel(dir, kLevel5, {},
                                            {"PlayerSpawn", "LevelExit", "Checkpoint", "Switch", "Gate", "Hazard",
                                             "Boss", "BossArena", "ArenaSeal"});
        Loadout loadout;
        loadout.abilities.sword = loadout.abilities.boomerang = loadout.abilities.doubleJump = true;
        loadout.maxHealth = 1000;
        session = std::make_unique<LevelSession>(renderer(), map, data.player, data.enemies, data.bosses, loadout,
                                                 LevelRecord{});
        wait(20);
    }
    const Player& player() const { return session->player(); }
    void tick() {
        if (session->update(keys.input(), kDt) == LevelSession::Event::Respawned) ++falls;
        keys.endTick();
    }
    void wait(int ticks) {
        for (int i = 0; i < ticks; ++i) tick();
    }
    void releaseAll() {
        for (SDL_Scancode k :
             {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_SPACE, SDL_SCANCODE_LSHIFT})
            keys.release(k);
    }
    void runTo(float x) {
        keys.press(SDL_SCANCODE_D);
        for (int i = 0; i < 60 * 30 && player().feet().x < x; ++i) tick();
        releaseAll();
        wait(30);
    }
    // Runs (or sprints) right, jumps at `takeoffX`, double jumps `second` ticks later, and stops on landing.
    void leap(float takeoffX, int second = 20, bool sprint = true) {
        keys.press(SDL_SCANCODE_D);
        if (sprint) keys.press(SDL_SCANCODE_LSHIFT);
        for (int i = 0; i < 600 && player().feet().x < takeoffX; ++i) tick();
        keys.press(SDL_SCANCODE_SPACE);
        for (int i = 1; i < 240; ++i) {
            if (i == second - 1) keys.release(SDL_SCANCODE_SPACE);
            if (i == second) keys.press(SDL_SCANCODE_SPACE);
            tick();
            if (i > second && player().grounded()) break;
        }
        releaseAll();
        wait(30);
    }
    // Takes the boomerang, jumps and throws up-right at the lever, then waits to catch it.
    void jumpThrow() {
        keys.press(SDL_SCANCODE_2);
        tick();
        keys.release(SDL_SCANCODE_2);
        keys.press(SDL_SCANCODE_SPACE);
        wait(14);
        keys.press(SDL_SCANCODE_RIGHT);
        keys.press(SDL_SCANCODE_UP);
        wait(5);  // the throw leaves after the two-press window
        keys.release(SDL_SCANCODE_RIGHT);
        keys.release(SDL_SCANCODE_UP);
        wait(115);
        releaseAll();
        wait(30);
    }
    // Same wall-jump climb as Level4Test.
    bool climb(float leftFace, float rightFace, float topY, int side = -1) {
        int cool = 0, touch = 0;
        for (int i = 0; i < 600; ++i) {
            const Player& p = player();
            const bool above = p.feet().y < topY - 12.f;
            keys.release(SDL_SCANCODE_A);
            keys.release(SDL_SCANCODE_D);
            keys.press((side < 0 && !above) ? SDL_SCANCODE_A : SDL_SCANCODE_D);
            const float face = side < 0 ? leftFace + 10.f : rightFace - 10.f;
            touch = std::abs(p.feet().x - face) <= 0.6f ? touch + 1 : 0;
            if (cool > 0) --cool;
            else keys.release(SDL_SCANCODE_SPACE);
            if (p.grounded() && cool == 0) {
                keys.press(SDL_SCANCODE_SPACE);
                cool = 12;
            } else if (!above && !p.grounded() && touch >= 2 && cool == 0) {
                keys.press(SDL_SCANCODE_SPACE);
                cool = 6;
                side = -side;
                touch = 0;
            }
            tick();
            if (player().grounded() && player().feet().y < topY + 26.f && player().feet().x > rightFace) {
                releaseAll();
                wait(30);
                return true;
            }
        }
        releaseAll();
        return false;
    }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
    int falls = 0;
};

TEST_F(Level5Route, CanBeRunFromTheSpawnToTheBossFight) {
    open();
    // 1. Opening run.
    leap(308.f);
    ASSERT_EQ(falls, 0) << "first gap";
    runTo(600.f);
    leap(660.f, 18, false);
    ASSERT_NEAR(player().feet().y, 512.f, 2.f) << "on the ledge, x=" << player().feet().x;
    leap(884.f);
    ASSERT_EQ(falls, 0) << "long gap";
    ASSERT_NEAR(player().feet().y, kFloorY, 2.f);

    // 2. Shaft.
    runTo(1490.f);
    ASSERT_TRUE(climb(1440.f, 1536.f, 352.f, /*side=*/1));

    // 3. Lever, spikes, gate.
    runTo(1830.f);
    leap(1880.f);
    ASSERT_GT(player().feet().x, 2112.f) << "cleared the spikes";
    jumpThrow();
    runTo(2600.f);
    ASSERT_GT(player().feet().x, 2400.f) << "gate A is open";

    // 4. Islands.
    runTo(3300.f);
    ASSERT_NEAR(player().feet().y, kFloorY, 2.f);
    leap(3478.f);
    leap(3830.f);
    leap(4182.f);
    ASSERT_EQ(falls, 0) << "island hops, x=" << player().feet().x;

    // 5. Final gauntlet.
    runTo(4760.f);
    ASSERT_TRUE(climb(4704.f, 4800.f, 416.f, /*side=*/1));
    runTo(5000.f);
    leap(5014.f);
    ASSERT_EQ(falls, 0) << "last gap";
    runTo(5300.f);
    jumpThrow();
    runTo(5600.f);
    ASSERT_GT(player().feet().x, 5500.f) << "gate B is open";

    // 6. Arena.
    runTo(5850.f);
    EXPECT_TRUE(session->bossStatus().has_value()) << "the fight starts";
    EXPECT_EQ(falls, 0);
}

TEST_F(Level5Route, BothGatesStayShutUntilTheirLeverIsHit) {
    for (const auto& [startX, topY, gateX] : {std::tuple{2300.f, 352.f, 2368.f}, std::tuple{5300.f, 416.f, 5472.f}}) {
        open();
        session->player().teleportToFeet({startX, topY});
        wait(20);
        leap(startX + 40.f);
        EXPECT_LT(player().feet().x, gateX) << "gate at x=" << gateX;
    }
}

TEST_F(Level5Route, LeversCanBeHitFromAForgivingRangeWithAJumpingUpThrow) {
    for (const auto& [leverX, topY] : {std::tuple{2240.f, 352.f}, std::tuple{5376.f, 416.f}}) {
        for (float distance : {50.f, 80.f, 110.f}) {
            open();
            session->player().teleportToFeet({leverX - distance, topY});
            wait(20);
            (void)session->takeSfx();
            jumpThrow();
            bool hit = false;
            for (Sfx s : session->takeSfx()) hit = hit || s == Sfx::SwitchOn;
            EXPECT_TRUE(hit) << "lever at x=" << leverX << " from " << distance << " px";
        }
    }
}
