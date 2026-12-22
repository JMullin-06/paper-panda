// Integration: a thrown boomerang must damage a breakable wall it bounces off, from any
// throw distance, and exactly once per throw (not once per leg).
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"

using namespace pp;
using test::kDt;

namespace {
// Level 3: a 3-hit breakable wall spans x = 960 on the ground floor (feet y = 640).
const char* kLevel3 = "levels/bamboo_forest/level_03.tmj";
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
        loadout.maxHealth = 1000;  // keep the nearby beetle from interrupting the throw
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel3), data.player,
                                                 data.enemies, data.bosses, loadout, LevelRecord{});
        session->player().teleportToFeet({kWallX - distance, kFloorY});
        ticks(20);
        keys.press(SDL_SCANCODE_D);  // face the wall
        tick();
        keys.release(SDL_SCANCODE_D);
        ticks(20);
        session->takeSfx();
        keys.click(SDL_BUTTON_RIGHT, true);
        keys.click(SDL_BUTTON_RIGHT, false);
        int cues = 0;
        for (int i = 0; i < 240; ++i) {
            tick();
            for (Sfx c : session->takeSfx())
                if (c == Sfx::Hit || c == Sfx::WallBreak) ++cues;
        }
        return cues;
    }

    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(BoomerangVsBreakable, DamagesTheWallExactlyOncePerThrowAtAnyReachableDistance) {
    for (float distance : {40.f, 80.f, 100.f, 130.f, 160.f})
        EXPECT_EQ(throwFrom(distance), 1) << "throw from " << distance << " px away";
}
