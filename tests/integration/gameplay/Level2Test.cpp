// Integration: Level 2 teaches the sword. The sword is found first, dummies are a safe place to
// practise, a pit comes next, and the exit stays shut until the guard beetle is defeated.
#include "world/LevelSession.hpp"
#include "world/TiledMap.hpp"

#include "GameData.hpp"
#include "Headless.hpp"

#include <map>

using namespace pp;
using test::kDt;

namespace {
const char* kLevel2 = "levels/bamboo_forest/level_02.tmj";
constexpr float kPitEdgeX = 31 * 32.f;  // the 2-tile pit starts at column 31
constexpr float kFightFromX = 1150.f;   // past the pit, where the beetle patrols
}  // namespace

TEST(Level2Layout, SwordFirstThenDummiesThenAPitThenAGuard) {
    const TiledMap map = TiledMap::load(test::assetPath(kLevel2));
    std::map<std::string, int> count;
    float swordX = 0.f, firstDummyX = 1e9f, lastDummyX = 0.f, guardX = 0.f, pitX = kPitEdgeX;
    bool exitNeedsClear = false;
    for (const TiledObject& o : map.objects) {
        ++count[o.type];
        if (o.type == "AbilityPickup") {
            EXPECT_EQ(o.properties.getString("ability"), "sword");
            swordX = o.bounds.x;
        } else if (o.type == "TrainingDummy") {
            firstDummyX = std::min(firstDummyX, o.bounds.x);
            lastDummyX = std::max(lastDummyX, o.bounds.x);
        } else if (o.type == "Enemy") {
            EXPECT_EQ(o.properties.getString("enemy"), "moss_beetle");
            guardX = o.bounds.x;
        } else if (o.type == "LevelExit") {
            exitNeedsClear = o.properties.getBool("needsEnemiesDefeated");
        }
    }
    EXPECT_EQ(count["AbilityPickup"], 1);
    EXPECT_EQ(count["TrainingDummy"], 3);
    EXPECT_EQ(count["Enemy"], 1) << "one enemy: the first real fight";
    EXPECT_TRUE(exitNeedsClear);
    EXPECT_GE(count["Checkpoint"], 1);
    EXPECT_GE(count["Hint"], 4);
    EXPECT_LT(swordX, firstDummyX) << "the sword comes before the dummies";
    EXPECT_LT(lastDummyX, pitX) << "practice happens before the pit";
    EXPECT_GT(guardX, pitX) << "the first enemy is beyond the pit";
    for (const char* forbidden : {"Hazard", "Boss", "Switch", "Gate", "MovingPlatform"})
        EXPECT_EQ(count[forbidden], 0) << forbidden;
}

class Level2Run : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    struct Outcome {
        bool reachedExit = false;
        bool pickedUpSword = false;
        int respawns = 0;
        int ticks = 0;
    };

    // Walks right, jumps the pit and (optionally) swings the sword once past it.
    Outcome run(bool fight, int maxTicks = 60 * 60) {
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel2), data.player, data.enemies,
                                                 data.bosses, Loadout{}, LevelRecord{});
        Outcome out;
        keys.press(SDL_SCANCODE_D);
        int holdJump = 0, cooldown = 0, swingGap = 0;
        for (; out.ticks < maxTicks; ++out.ticks) {
            const Player& p = session->player();
            if (cooldown > 0) --cooldown;
            if (holdJump == 0 && cooldown == 0 && p.grounded() && p.feet().x >= kPitEdgeX - 10.f &&
                p.feet().x < kPitEdgeX - 2.f) {
                keys.press(SDL_SCANCODE_SPACE);
                holdJump = 25;
                cooldown = 30;
            }
            if (holdJump > 0 && --holdJump == 0) keys.release(SDL_SCANCODE_SPACE);
            if (fight && p.feet().x >= kFightFromX && --swingGap <= 0) {
                keys.press(SDL_SCANCODE_RIGHT);
                swingGap = 14;
            } else if (swingGap == 12) {
                keys.release(SDL_SCANCODE_RIGHT);
            }
            const auto ev = session->update(keys.input(), kDt);
            keys.endTick();
            if (ev == LevelSession::Event::AbilityUnlocked) out.pickedUpSword = true;
            if (ev == LevelSession::Event::Respawned) ++out.respawns;
            if (ev == LevelSession::Event::ReachedExit) {
                out.reachedExit = true;
                break;
            }
        }
        return out;
    }

    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(Level2Run, TheExitIsShutUntilTheGuardIsDefeated) {
    const Outcome o = run(/*fight=*/false, 60 * 30);
    EXPECT_TRUE(o.pickedUpSword) << "walking right passes through the sword pickup";
    EXPECT_FALSE(o.reachedExit) << "walking past the beetle does not open the exit";
    EXPECT_TRUE(session->exitWaitingForEnemies());
}

TEST_F(Level2Run, DefeatingTheGuardOpensTheExitAndTheLevelCanBeFinished) {
    const Outcome o = run(/*fight=*/true);
    EXPECT_TRUE(o.pickedUpSword);
    EXPECT_TRUE(o.reachedExit) << "gave up after " << o.ticks << " ticks";
    EXPECT_FALSE(session->exitWaitingForEnemies());
}

TEST_F(Level2Run, ThePitCanBeCrossedByWalkingAlone) {
    const Outcome o = run(/*fight=*/true);
    EXPECT_EQ(o.respawns, 0) << "a normal jump at the edge clears the 2-tile pit";
}
