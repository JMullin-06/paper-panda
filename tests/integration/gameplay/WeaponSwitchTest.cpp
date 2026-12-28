// Integration: switching weapon slots inside a level leaves everything else alone.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

using namespace pp;
using test::kDt;

class WeaponSwitch : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void open(bool sword, bool boomerang) {
        const auto map = test::derivedLevel(dir, "levels/bamboo_forest/level_03.tmj", {}, {"PlayerSpawn"});
        loadout.abilities.sword = sword;
        loadout.abilities.boomerang = boomerang;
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
    void tap(SDL_Scancode sc) {
        keys.press(sc);
        tick();
        keys.release(sc);
    }
    WeaponSlot active() const { return session->player().activeSlot(); }

    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    Loadout loadout;
    std::unique_ptr<LevelSession> session;
};

TEST_F(WeaponSwitch, NumberKeysPickAnOwnedSlot) {
    open(true, true);
    EXPECT_EQ(active(), WeaponSlot::Melee);
    tap(SDL_SCANCODE_2);
    EXPECT_EQ(active(), WeaponSlot::Ranged);
    tap(SDL_SCANCODE_3);
    EXPECT_EQ(active(), WeaponSlot::Ranged) << "no magic weapon yet";
    tap(SDL_SCANCODE_1);
    EXPECT_EQ(active(), WeaponSlot::Melee);
}

TEST_F(WeaponSwitch, SwitchingDoesNotInterruptAThrowOrMovement) {
    open(true, true);
    keys.press(SDL_SCANCODE_D);
    wait(10);
    keys.manager().setBindings(Action::BoomerangThrow, {Binding::key(SDL_SCANCODE_K)});
    tap(SDL_SCANCODE_K);
    ASSERT_TRUE(session->player().boomerangInFlight());
    const float x = session->player().feet().x;
    tap(SDL_SCANCODE_2);
    tap(SDL_SCANCODE_1);
    EXPECT_TRUE(session->player().boomerangInFlight());
    EXPECT_GT(session->player().feet().x, x);
}

TEST_F(WeaponSwitch, AShopPurchaseKeepsTheActiveSlot) {
    open(true, true);
    tap(SDL_SCANCODE_2);
    session->applyLoadout(loadout);
    EXPECT_EQ(active(), WeaponSlot::Ranged);
}
