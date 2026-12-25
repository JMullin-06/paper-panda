// Integration: Level 3 teaches the boomerang. It is picked up first, a bat shows it works at range,
// and a lever beyond some spikes (which only the boomerang can reach) opens the gate to the exit.
#include "world/LevelSession.hpp"
#include "world/TiledMap.hpp"

#include "GameData.hpp"
#include "Headless.hpp"

#include <map>

using namespace pp;
using test::kDt;

namespace {
const char* kLevel3 = "levels/bamboo_forest/level_03.tmj";
constexpr float kSpikesX = 41 * 32.f;
constexpr float kThrowFromX = 1280.f;  // standing at the spikes' edge, the lever is ~130 px away
}  // namespace

TEST(Level3Layout, BoomerangFirstThenABatThenALeverBehindSpikes) {
    const TiledMap map = TiledMap::load(test::assetPath(kLevel3));
    std::map<std::string, int> count;
    float pickupX = 0, batX = 0, spikesX = 0, leverX = 0, gateX = 0;
    std::string leverTarget, gateId;
    for (const TiledObject& o : map.objects) {
        ++count[o.type];
        if (o.type == "AbilityPickup") {
            EXPECT_EQ(o.properties.getString("ability"), "boomerang");
            pickupX = o.bounds.x;
        } else if (o.type == "Enemy") {
            EXPECT_EQ(o.properties.getString("enemy"), "paper_bat");
            batX = o.bounds.x;
        } else if (o.type == "Hazard") {
            spikesX = o.bounds.x;
        } else if (o.type == "Switch") {
            leverX = o.bounds.x;
            leverTarget = o.properties.getString("target");
        } else if (o.type == "Gate") {
            gateX = o.bounds.x;
            gateId = o.properties.getString("id");
        }
    }
    EXPECT_EQ(count["AbilityPickup"], 1);
    EXPECT_EQ(count["Enemy"], 1);
    EXPECT_EQ(count["Switch"], 1);
    EXPECT_EQ(count["Gate"], 1);
    EXPECT_FALSE(leverTarget.empty());
    EXPECT_EQ(leverTarget, gateId) << "the lever must open the gate";
    EXPECT_LT(pickupX, batX) << "the boomerang comes before the bat";
    EXPECT_LT(batX, spikesX);
    EXPECT_LT(spikesX, leverX) << "the lever sits beyond the spikes";
    EXPECT_LT(leverX, gateX) << "and the gate comes after the lever";
    EXPECT_GE(count["Hint"], 4);
    EXPECT_GE(count["Checkpoint"], 2);
    EXPECT_EQ(count["Breakable"], 0);
}

class Level3Run : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    struct Outcome {
        bool reachedExit = false;
        int ticks = 0;
        int sparks = 0;
    };

    // Walks right and stops at the spikes. With `throwBoomerang` it throws at the lever meanwhile.
    // After twelve seconds it sprint-jumps the spikes and walks on to the exit (or the gate).
    Outcome run(bool throwBoomerang, int maxTicks = 60 * 60) {
        Loadout loadout;
        loadout.maxHealth = 1000;  // the bat is not what this test is about
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel3), data.player, data.enemies,
                                                 data.bosses, loadout, LevelRecord{});
        Outcome out;
        keys.press(SDL_SCANCODE_D);
        int throwGap = 0, holdJump = 0, cooldown = 0;
        bool atSpikes = false, crossing = false;
        for (; out.ticks < maxTicks; ++out.ticks) {
            const Player& p = session->player();
            if (!atSpikes && p.feet().x >= kThrowFromX) {
                atSpikes = true;
                keys.release(SDL_SCANCODE_D);
            }
            if (atSpikes && !crossing && throwBoomerang && --throwGap <= 0) {
                keys.press(SDL_SCANCODE_RIGHT);
                throwGap = 45;
            } else if (throwGap == 40) {
                keys.release(SDL_SCANCODE_RIGHT);
            }
            if (atSpikes && !crossing && out.ticks > 60 * 12) {  // twelve seconds is plenty
                crossing = true;
                keys.press(SDL_SCANCODE_D);
                keys.press(SDL_SCANCODE_LSHIFT);
            }
            if (crossing && holdJump == 0 && cooldown == 0 && p.grounded() && p.feet().x >= kSpikesX - 20.f &&
                p.feet().x < kSpikesX - 6.f) {
                keys.press(SDL_SCANCODE_SPACE);
                holdJump = 25;
                cooldown = 40;
            }
            if (cooldown > 0) --cooldown;
            if (holdJump > 0 && --holdJump == 0) keys.release(SDL_SCANCODE_SPACE);
            const std::size_t sparksBefore = session->linkPulseCount();
            const auto ev = session->update(keys.input(), kDt);
            keys.endTick();
            if (session->linkPulseCount() > sparksBefore) ++out.sparks;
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

TEST_F(Level3Run, TheGateStaysShutWithoutTheBoomerang) {
    // Without throwing, the player crosses the spikes anyway but is stopped by the gate.
    const Outcome o = run(/*throwBoomerang=*/false, 60 * 40);
    EXPECT_FALSE(o.reachedExit);
    EXPECT_GT(session->player().feet().x, 44 * 32.f) << "it did get past the spikes";
    EXPECT_LT(session->player().feet().x, 49 * 32.f) << "and was stopped by the gate";
}

TEST_F(Level3Run, HittingTheLeverWithTheBoomerangOpensTheWayToTheExit) {
    const Outcome o = run(/*throwBoomerang=*/true);
    EXPECT_TRUE(o.reachedExit) << "gave up after " << o.ticks << " ticks";
    EXPECT_EQ(o.sparks, 1) << "one spark, however often the used lever is hit";
    EXPECT_EQ(session->linkPulseCount(), 0u) << "the spark has arrived and gone";
}

TEST_F(Level3Run, TheBoomerangKillsTheBat) {
    Loadout loadout;
    loadout.abilities.boomerang = true;
    loadout.maxHealth = 1000;
    session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel3), data.player, data.enemies,
                                             data.bosses, loadout, LevelRecord{});
    session->player().teleportToFeet({27 * 32.f, 640.f});  // two tiles from where the bat hovers
    keys.press(SDL_SCANCODE_D);
    bool batDied = false;
    for (int i = 0; i < 60 * 20 && !batDied; ++i) {
        if (i % 40 == 5) keys.press(SDL_SCANCODE_RIGHT);
        if (i % 40 == 10) keys.release(SDL_SCANCODE_RIGHT);
        session->update(keys.input(), kDt);
        keys.endTick();
        for (Sfx c : session->takeSfx())
            if (c == Sfx::EnemyDie) batDied = true;
    }
    EXPECT_TRUE(batDied);
}
