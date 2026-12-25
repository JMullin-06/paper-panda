// Integration: Level 4 teaches the Jump Boots. Scripted "players" show that each section can be done
// with the boots and cannot be done without them:
//   - a practice ledge 4 tiles up (double jump),
//   - shaft 1: wall jumps between two walls, 7 tiles up,
//   - shaft 2: walls that start 4 tiles above the floor, so a double jump is needed to grab one,
//     followed by wall jumps to the exit ledge.
#include "world/LevelSession.hpp"
#include "world/TiledMap.hpp"

#include "GameData.hpp"
#include "Headless.hpp"

#include <cmath>
#include <map>

using namespace pp;
using test::kDt;

namespace {
const char* kLevel4 = "levels/bamboo_forest/level_04.tmj";
constexpr float kFloorY = 832.f;
// Shaft 1: interior between x = 960 (left wall's right face) and 1056 (right wall's left face).
constexpr float kShaft1Left = 960.f, kShaft1Right = 1056.f, kShaft1TopY = 608.f;
// Shaft 2: 1504 and 1600; the exit ledge (right of x = 1600) is at y = 544.
constexpr float kShaft2Left = 1504.f, kShaft2Right = 1600.f, kShaft2TopY = 544.f;
constexpr float kCapsuleRadius = 10.f;
}  // namespace

TEST(Level4Layout, BootsFirstThenPracticeThenTwoShafts) {
    const TiledMap map = TiledMap::load(test::assetPath(kLevel4));
    std::map<std::string, int> count;
    float bootsX = 0, spawnX = 1e9f;
    for (const TiledObject& o : map.objects) {
        ++count[o.type];
        if (o.type == "AbilityPickup") {
            EXPECT_EQ(o.properties.getString("ability"), "doubleJump");
            bootsX = o.bounds.x;
        }
        if (o.type == "PlayerSpawn") spawnX = o.bounds.x;
    }
    EXPECT_EQ(count["AbilityPickup"], 1);
    EXPECT_LT(spawnX, bootsX) << "the boots are found, not handed over";
    EXPECT_EQ(count["Relic"], 1) << "a secret relic on the high ledge";
    EXPECT_GE(count["Checkpoint"], 2);
    EXPECT_GE(count["Hint"], 4);
    EXPECT_GE(count["Coin"], 6);
    for (const char* forbidden : {"Enemy", "Hazard", "Boss", "Switch", "Gate", "MovingPlatform"})
        EXPECT_EQ(count[forbidden], 0) << forbidden << " would blur what this level teaches";
}

class Level4Routes : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void open(bool boots, float feetX, float feetY = kFloorY) {
        Loadout loadout;
        loadout.abilities.doubleJump = boots;
        loadout.maxHealth = 1000;
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel4), data.player, data.enemies,
                                                 data.bosses, loadout, LevelRecord{});
        session->player().teleportToFeet({feetX, feetY});
        for (int i = 0; i < 20; ++i) tick();
    }
    void openAtSpawn() {
        Loadout loadout;  // nothing unlocked: the boots must be picked up on the way
        loadout.maxHealth = 1000;
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel4), data.player, data.enemies,
                                                 data.bosses, loadout, LevelRecord{});
    }
    LevelSession::Event tick() {
        const auto ev = session->update(keys.input(), kDt);
        keys.endTick();
        return ev;
    }
    void releaseAll() {
        for (SDL_Scancode k : {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_SPACE}) keys.release(k);
    }
    const Player& player() const { return session->player(); }

    // Runs right and double jumps up onto the practice ledge (surface y = 704, x = 480..608).
    bool reachesPracticeLedge(int secondPressDelay) {
        keys.press(SDL_SCANCODE_D);
        bool jumped = false, onLedge = false;
        int since = -1;
        for (int i = 0; i < 240; ++i) {
            if (!jumped && player().grounded() && player().feet().x >= 400.f) {
                keys.press(SDL_SCANCODE_SPACE);
                jumped = true;
                since = 0;
            }
            if (since >= 0) {
                ++since;
                if (since == secondPressDelay - 1) keys.release(SDL_SCANCODE_SPACE);
                if (since == secondPressDelay) keys.press(SDL_SCANCODE_SPACE);
                if (since == secondPressDelay + 3) keys.release(SDL_SCANCODE_SPACE);
            }
            tick();
            if (player().grounded() && std::abs(player().feet().y - 704.f) < 3.f) onLedge = true;
        }
        releaseAll();
        return onLedge;
    }

    // Wall-jumps up between two walls. Returns true once standing on the ledge at `topY` right of
    // `rightFace`. `entryDelay` >= 0 adds a double jump that many ticks after the first jump.
    bool climb(float leftFace, float rightFace, float topY, int entryDelay) {
        int side = -1, cool = 0, touchTicks = 0;
        bool airJumped = false;
        for (int i = 0; i < 60 * 10; ++i) {
            const Player& p = player();
            const bool above = p.feet().y < topY - 12.f;
            keys.release(SDL_SCANCODE_A);
            keys.release(SDL_SCANCODE_D);
            keys.press((side < 0 && !above) ? SDL_SCANCODE_A : SDL_SCANCODE_D);
            const float face = side < 0 ? leftFace + kCapsuleRadius : rightFace - kCapsuleRadius;
            touchTicks = std::abs(p.feet().x - face) <= 0.6f ? touchTicks + 1 : 0;
            if (cool > 0) --cool;
            else keys.release(SDL_SCANCODE_SPACE);  // a key stays held until its timer runs out
            if (p.grounded() && cool == 0 && (entryDelay >= 0 || !airJumped)) {
                keys.press(SDL_SCANCODE_SPACE);
                cool = entryDelay >= 0 ? entryDelay : 6;  // hold the first jump for full height
                airJumped = entryDelay < 0;
            } else if (entryDelay >= 0 && !airJumped && !p.grounded() && cool == 0) {
                keys.press(SDL_SCANCODE_SPACE);  // the double jump
                cool = 4;
                airJumped = true;
            } else if (!above && !p.grounded() && touchTicks >= 2 && cool == 0) {
                keys.press(SDL_SCANCODE_SPACE);  // wall jump: kicks away from the wall
                cool = 6;
                side = -side;
                touchTicks = 0;
            }
            tick();
            if (player().grounded() && player().feet().y < topY + 26.f && player().feet().x > rightFace) {
                releaseAll();
                return true;
            }
        }
        releaseAll();
        return false;
    }

    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(Level4Routes, PracticeLedgeNeedsADoubleJump) {
    bool anyDelayWorks = false;
    for (int delay : {14, 18, 22, 26}) {
        open(true, 380.f);
        anyDelayWorks = anyDelayWorks || reachesPracticeLedge(delay);
    }
    EXPECT_TRUE(anyDelayWorks) << "with the boots, a double jump reaches the ledge";

    for (int delay : {14, 22}) {
        open(false, 380.f);
        EXPECT_FALSE(reachesPracticeLedge(delay)) << "without the boots the ledge is out of reach";
    }
}

TEST_F(Level4Routes, ShaftOneCanBeClimbedWithWallJumpsAndNotWithout) {
    open(true, 1000.f);
    EXPECT_TRUE(climb(kShaft1Left, kShaft1Right, kShaft1TopY, /*entryDelay=*/-1));
    open(false, 1000.f);
    EXPECT_FALSE(climb(kShaft1Left, kShaft1Right, kShaft1TopY, -1)) << "no wall jump without the boots";
}

TEST_F(Level4Routes, ShaftTwoNeedsBothTheDoubleJumpAndTheWallJumps) {
    bool anyRouteWorks = false;
    for (int delay : {12, 14, 16}) {
        open(true, 1550.f);
        anyRouteWorks = anyRouteWorks || climb(kShaft2Left, kShaft2Right, kShaft2TopY, delay);
    }
    EXPECT_TRUE(anyRouteWorks) << "double jump to a wall, then wall-jump to the exit ledge";

    for (int delay : {12, 14, 16, 18, 22}) {
        open(false, 1550.f);
        EXPECT_FALSE(climb(kShaft2Left, kShaft2Right, kShaft2TopY, delay)) << "delay " << delay;
    }
}

TEST_F(Level4Routes, ASingleJumpCannotGetAlongsideTheHighWalls) {
    // With the boots but only ever one jump from the floor, the walls' lower edge stays out of reach.
    open(true, 1550.f);
    keys.press(SDL_SCANCODE_A);
    keys.press(SDL_SCANCODE_SPACE);
    float highest = kFloorY;
    for (int i = 0; i < 90; ++i) {
        if (i == 30) keys.release(SDL_SCANCODE_SPACE);
        tick();
        highest = std::min(highest, player().feet().y);
    }
    releaseAll();
    EXPECT_GT(highest, 704.f + 10.f) << "one jump tops out below the wall bottoms (y = 704)";
}

TEST_F(Level4Routes, ShaftOnesLeftWallCannotBeJumpedFromTheSecretLedge) {
    open(true, 660.f, 576.f);  // on the secret ledge (cols 19-21, row 18)
    keys.press(SDL_SCANCODE_D);
    for (int i = 0; i < 180; ++i) {
        if (i % 20 == 5) keys.press(SDL_SCANCODE_SPACE);
        if (i % 20 == 17) keys.release(SDL_SCANCODE_SPACE);
        tick();
        ASSERT_LT(player().feet().x, 29.f * 32.f);
    }
    releaseAll();
}

TEST_F(Level4Routes, FallingFromTheCrumblingPlatformsLandsBackOnTheFloor) {
    open(true, 58.f * 32.f, 17.f * 32.f);
    for (int i = 0; i < 150; ++i) tick();
    EXPECT_NEAR(player().feet().y, kFloorY, 2.f) << "so the shaft has to be climbed again";
}

TEST_F(Level4Routes, TheWholeLevelCanBeFinishedFromTheSpawn) {
    openAtSpawn();
    // 1. Walk right, picking up the boots on the way, into the first shaft.
    keys.press(SDL_SCANCODE_D);
    bool gotBoots = false;
    for (int i = 0; i < 60 * 20 && !(player().feet().x >= 1000.f && player().grounded()); ++i)
        gotBoots = tick() == LevelSession::Event::AbilityUnlocked || gotBoots;
    releaseAll();
    ASSERT_TRUE(gotBoots);
    ASSERT_GE(player().feet().x, 1000.f) << "reached the foot of shaft 1";
    for (int i = 0; i < 30; ++i) tick();

    // 2. Wall-jump up shaft 1.
    ASSERT_TRUE(climb(kShaft1Left, kShaft1Right, kShaft1TopY, -1));

    // 3. Walk off the ledge and on to the foot of shaft 2.
    keys.press(SDL_SCANCODE_D);
    for (int i = 0; i < 60 * 20 && !(player().feet().x >= 1550.f && player().grounded()); ++i) tick();
    releaseAll();
    ASSERT_GE(player().feet().x, 1550.f);
    ASSERT_NEAR(player().feet().y, kFloorY, 2.f);
    for (int i = 0; i < 30; ++i) tick();

    // 4. Double jump to a wall and wall-jump up to the exit ledge.
    ASSERT_TRUE(climb(kShaft2Left, kShaft2Right, kShaft2TopY, /*entryDelay=*/12));

    // 5. Hop the crumbling platforms to the exit: jump from each edge before it gives way.
    keys.press(SDL_SCANCODE_D);
    bool reachedExit = false;
    const float edges[] = {1752.f, 1880.f, 2008.f, 2136.f};
    int next = 0, held = 0;
    for (int i = 0; i < 60 * 10 && !reachedExit; ++i) {
        if (held > 0 && --held == 0) keys.release(SDL_SCANCODE_SPACE);
        if (next < 4 && player().grounded() && player().feet().x >= edges[next]) {
            keys.press(SDL_SCANCODE_SPACE);
            held = 8;  // a short hop, about one platform and gap
            ++next;
        }
        reachedExit = tick() == LevelSession::Event::ReachedExit;
    }
    EXPECT_TRUE(reachedExit);
}
