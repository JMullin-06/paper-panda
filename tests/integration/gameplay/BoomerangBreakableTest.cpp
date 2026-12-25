// Integration: a thrown boomerang must damage a breakable wall it bounces off, from any
// throw distance, and exactly once per throw (not once per leg).
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

using namespace pp;
using test::kDt;

namespace {
// A flat floor (feet y = 640) with a 4-tile-high, 3-hit breakable wall whose left face is at x = 960.
constexpr float kWallX = 960.f;
constexpr float kFloorY = 640.f;
}  // namespace

class BoomerangVsBreakable : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void tick() {
        session->update(keys.input(), kDt);
        keys.endTick();
    }
    void ticks(int n) {
        for (int i = 0; i < n; ++i) tick();
    }

    // Counts wall-damage cues produced by one throw from `distance` px left of the wall.
    int throwFrom(float distance) {
        Loadout loadout;
        loadout.abilities.boomerang = true;
        loadout.maxHealth = 1000;
        const auto map = test::derivedLevel(
            dir, "levels/bamboo_forest/level_03.tmj",
            {test::tiledObject(50, "Breakable", kWallX, 512, 32, 128, {{"hits", 3}})});
        session = std::make_unique<LevelSession>(renderer(), map, data.player, data.enemies, data.bosses,
                                                 loadout, LevelRecord{});
        session->player().teleportToFeet({kWallX - distance, kFloorY});
        ticks(20);
        keys.press(SDL_SCANCODE_D);  // face the wall
        tick();
        keys.release(SDL_SCANCODE_D);
        ticks(20);
        session->takeSfx();
        keys.manager().setBindings(Action::BoomerangThrow, {Binding::key(SDL_SCANCODE_K)});
        keys.press(SDL_SCANCODE_K);
        keys.release(SDL_SCANCODE_K);
        int cues = 0;
        for (int i = 0; i < 240; ++i) {
            tick();
            for (Sfx c : session->takeSfx())
                if (c == Sfx::Hit || c == Sfx::WallBreak) ++cues;
        }
        return cues;
    }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(BoomerangVsBreakable, DamagesTheWallExactlyOncePerThrowAtAnyReachableDistance) {
    for (float distance : {40.f, 80.f, 100.f, 130.f, 160.f})
        EXPECT_EQ(throwFrom(distance), 1) << "throw from " << distance << " px away";
}
