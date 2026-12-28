// Integration: in a real level, clicking does nothing, with fresh bindings and with the
// bindings an old save (mouse attacks) would produce. The keyboard still attacks.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

using namespace pp;
using test::kDt;

class MouseInLevel : public test::HeadlessTest {
  protected:
    void SetUp() override {
        const auto map = test::derivedLevel(dir, "levels/bamboo_forest/level_03.tmj", {}, {"PlayerSpawn"});
        Loadout loadout;
        loadout.abilities.sword = loadout.abilities.boomerang = true;
        session = std::make_unique<LevelSession>(renderer(), map, data.player, data.enemies, data.bosses, loadout,
                                                 LevelRecord{});
        wait(30);
    }
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void tick() {
        session->update(keys.input(), kDt);
        keys.endTick();
    }
    void wait(int ticks) {
        for (int i = 0; i < ticks; ++i) tick();
    }
    void expectClicksDoNothing() {
        for (const Uint8 button : {SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT}) {
            for (const SDL_Scancode slot : {SDL_SCANCODE_1, SDL_SCANCODE_2}) {
                keys.press(slot);
                tick();
                keys.release(slot);
                keys.click(button, true);
                for (int i = 0; i < 10; ++i) {
                    tick();
                    EXPECT_FALSE(session->player().attacking()) << int(button);
                    EXPECT_FALSE(session->player().boomerangInFlight()) << int(button);
                }
                keys.click(button, false);
            }
        }
    }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(MouseInLevel, ClicksNeverAttack) {
    expectClicksDoNothing();
}

TEST_F(MouseInLevel, ClicksNeverAttackAfterLoadingAnOldSave) {
    keys.manager().applySavedBindings(BindingTable{});  // what mouse-only entries load as
    expectClicksDoNothing();
}

TEST_F(MouseInLevel, ArrowKeysStillSwingAndThrow) {
    keys.press(SDL_SCANCODE_RIGHT);
    tick();
    EXPECT_TRUE(session->player().attacking());
    keys.release(SDL_SCANCODE_RIGHT);
    wait(60);

    keys.press(SDL_SCANCODE_2);
    tick();
    keys.release(SDL_SCANCODE_2);
    keys.press(SDL_SCANCODE_RIGHT);
    wait(10);
    EXPECT_TRUE(session->player().boomerangInFlight());
}
