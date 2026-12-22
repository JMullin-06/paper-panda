// Integration: Level 1 is the movement tutorial. It must be finishable with nothing but
// walking, jumping and sprinting, contain no combat, and its wide gap must require a sprint.
#include "world/LevelSession.hpp"
#include "world/TiledMap.hpp"

#include "GameData.hpp"
#include "Headless.hpp"

#include <algorithm>
#include <map>

using namespace pp;
using test::kDt;

namespace {
const char* kLevel1 = "levels/bamboo_forest/level_01.tmj";

// Where the bot presses jump: just before the 2-tile block, pit A (2 tiles) and pit B (4 tiles).
constexpr float kJumpAt[] = {360.f, 630.f, 1468.f};
}  // namespace

TEST(Level1Layout, TeachesMovementWithoutCombatOrHazards) {
    const TiledMap map = TiledMap::load(test::assetPath(kLevel1));
    std::map<std::string, int> count;
    for (const TiledObject& o : map.objects) ++count[o.type];

    EXPECT_EQ(count["PlayerSpawn"], 1);
    EXPECT_EQ(count["LevelExit"], 1);
    EXPECT_GE(count["Coin"], 8) << "coins teach collection and reward exploring";
    EXPECT_GE(count["Checkpoint"], 2) << "one before each gap";
    EXPECT_GE(count["Hint"], 4);
    for (const char* forbidden : {"Enemy", "TrainingDummy", "Hazard", "AbilityPickup", "Boss", "Switch",
                                  "Gate", "Breakable", "MovingPlatform", "CollapsingPlatform"})
        EXPECT_EQ(count[forbidden], 0) << forbidden << " does not belong in the movement tutorial";
}

TEST(Level1Layout, EveryHintHasText) {
    const TiledMap map = TiledMap::load(test::assetPath(kLevel1));
    for (const TiledObject& o : map.objects)
        if (o.type == "Hint") {
            EXPECT_FALSE(o.properties.getString("text").empty()) << o.name;
        }
}

class Level1Run : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    struct Outcome {
        bool reachedExit = false;
        int respawns = 0;
        int ticks = 0;
        float lastRespawnX = 0.f;
    };

    // A bot that holds right (and optionally sprint) and jumps at fixed x positions.
    Outcome run(bool sprint, int maxTicks = 60 * 60) {
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel1), data.player, data.enemies,
                                                 data.bosses, Loadout{}, LevelRecord{});
        Outcome out;
        keys.press(SDL_SCANCODE_D);
        if (sprint) keys.press(SDL_SCANCODE_LSHIFT);
        int holdJump = 0;
        int cooldown = 0;
        for (; out.ticks < maxTicks; ++out.ticks) {
            const Player& p = session->player();
            if (cooldown > 0) --cooldown;
            if (holdJump == 0 && cooldown == 0 && p.grounded()) {
                for (float x : kJumpAt) {
                    if (p.feet().x >= x && p.feet().x < x + 8.f) {
                        keys.press(SDL_SCANCODE_SPACE);
                        holdJump = 25;  // hold for the full-height jump
                        cooldown = 20;
                        break;
                    }
                }
            }
            if (holdJump > 0 && --holdJump == 0) keys.release(SDL_SCANCODE_SPACE);
            const auto ev = session->update(keys.input(), kDt);
            keys.endTick();
            if (ev == LevelSession::Event::Respawned) {
                ++out.respawns;
                out.lastRespawnX = session->player().feet().x;
            }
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

TEST_F(Level1Run, CanBeFinishedBySprintingAndJumping) {
    const Outcome o = run(/*sprint=*/true);
    EXPECT_TRUE(o.reachedExit) << "gave up after " << o.ticks << " ticks";
    EXPECT_EQ(o.respawns, 0) << "a clean run never falls into a pit";
    EXPECT_LT(o.ticks, 60 * 30) << "the level is short";
}

TEST_F(Level1Run, TheWideGapCannotBeCrossedByWalking) {
    const Outcome o = run(/*sprint=*/false, 60 * 40);
    EXPECT_FALSE(o.reachedExit);
    ASSERT_GE(o.respawns, 1) << "a walking jump falls short of the 4-tile gap";
    EXPECT_GT(o.lastRespawnX, 1300.f) << "the bot cleared pit A and fell into pit B (second checkpoint)";
}
