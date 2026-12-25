#include "gameplay/WeaponInventory.hpp"
#include "save/SaveFile.hpp"
#include "ui/Menu.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

namespace pp {
namespace {

class WeaponInventoryTest : public ::testing::Test {
  protected:
    WeaponCatalog catalog = WeaponCatalog::load(test::assetPath("data/weapons.json"));
    WeaponInventory inv;
    Abilities abilities;
};

TEST_F(WeaponInventoryTest, UnownedAndEmptySlotsCannotBeSelected) {
    abilities.sword = true;
    EXPECT_FALSE(inv.select(catalog, WeaponSlot::Ranged, abilities));
    EXPECT_FALSE(inv.select(catalog, WeaponSlot::Magic, abilities));
    EXPECT_EQ(inv.active(), WeaponSlot::Melee);
}

TEST_F(WeaponInventoryTest, SwitchesBetweenOwnedWeapons) {
    abilities.sword = abilities.boomerang = true;
    EXPECT_TRUE(inv.select(catalog, WeaponSlot::Ranged, abilities));
    EXPECT_EQ(inv.weapon(catalog, inv.active())->id, "boomerang");
    EXPECT_FALSE(inv.select(catalog, WeaponSlot::Ranged, abilities)) << "already active";
    EXPECT_TRUE(inv.select(catalog, WeaponSlot::Melee, abilities));
}

TEST_F(WeaponInventoryTest, SettlesOnAWeaponYouActuallyOwn) {
    abilities.boomerang = true;
    inv.settle(catalog, abilities);
    EXPECT_EQ(inv.active(), WeaponSlot::Ranged);
}

TEST_F(WeaponInventoryTest, AnUnknownOrMisplacedIdFallsBackToTheSlotsOwnWeapon) {
    inv.equipped = {"boomerang", "no_such_weapon", ""};
    EXPECT_EQ(inv.weapon(catalog, WeaponSlot::Melee)->id, "sword");
    EXPECT_EQ(inv.weapon(catalog, WeaponSlot::Ranged)->id, "boomerang");
}

TEST_F(WeaponInventoryTest, EquippedWeaponsSurviveASaveAndOldSavesGetDefaults) {
    test::TempDir dir;
    SaveFile file(dir / "save.json");
    SaveData data;
    data.progress.equipWeapon(WeaponSlot::Magic, "future_wand");
    file.save(data);
    EXPECT_EQ(file.load().data.progress.equippedWeapons(), (EquippedWeapons{"sword", "boomerang", "future_wand"}));

    dir.write("save.json", R"({"version":2,"progress":{"coins":3}})");
    EXPECT_EQ(file.load().data.progress.equippedWeapons(), defaultEquippedWeapons());
}

TEST(MenuScroll, KeepsTheSelectionOnScreen) {
    MenuList menu;
    menu.setItems(std::vector<MenuItem>(10, {"row", "", true}), 9);
    menu.showSelected(15);
    EXPECT_EQ(menu.first(), 0) << "short lists never scroll";

    menu.setItems(std::vector<MenuItem>(19, {"row", "", true}));
    for (int i = 0; i < 19; ++i) {
        menu.showSelected(15);
        EXPECT_TRUE(menu.selected() >= menu.first() && menu.selected() < menu.first() + 15) << i;
        menu.move(1);
    }
}

} // namespace
} // namespace pp
