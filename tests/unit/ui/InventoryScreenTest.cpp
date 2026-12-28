#include "ui/screens/InventoryScreen.hpp"

#include "TestSupport.hpp"
#include "save/SaveFile.hpp"

#include <gtest/gtest.h>

#include <fstream>

using namespace pp;
using screens::InvTab;

namespace {
// Two swords, so there is a choice to make (the shipped catalog has one weapon per slot).
struct Inventory : ::testing::Test {
    test::TempDir dir;
    ItemDatabase items = ItemDatabase::load(test::assetPath("data/items.json"));
    WeaponCatalog weapons = load();
    ProgressState progress;

    WeaponCatalog load() {
        std::ofstream(dir / "weapons.json") << R"({"catalog": [
            {"id": "sword", "name": "Sword", "slot": "melee", "ability": "sword"},
            {"id": "other", "name": "Other blade", "slot": "melee", "ability": "sword"},
            {"id": "boomerang", "name": "Boomerang", "slot": "ranged", "ability": "boomerang"}]})";
        return WeaponCatalog::load(dir / "weapons.json");
    }
    screens::InventoryData data() {
        return {progress, items, weapons, 5};
    }
    bool equip(InvTab tab, std::size_t row) {
        return screens::equipEntry(tab, screens::inventoryEntries(tab, data())[row], progress, weapons);
    }
};
} // namespace

TEST_F(Inventory, OnlyOwnedWeaponsAreListedAndEquipped) {
    EXPECT_TRUE(screens::inventoryEntries(InvTab::Melee, data()).empty());
    EXPECT_FALSE(
        screens::equipEntry(InvTab::Melee, {"other", "Other blade", ""}, progress, weapons));
    EXPECT_EQ(progress.equippedWeapons()[0], "sword");
    progress.abilities().unlock("sword");
    EXPECT_TRUE(equip(InvTab::Melee, 1));
    EXPECT_EQ(screens::inventoryEntries(InvTab::Melee, data())[1].status, "EQUIPPED");
}

TEST_F(Inventory, TabsAppearOnlyOnceTheyHoldSomething) {
    using Tabs = std::vector<InvTab>;
    EXPECT_EQ(screens::inventoryTabs(data()), Tabs{InvTab::Skins});
    progress.abilities().unlock("boomerang");
    EXPECT_EQ(screens::inventoryTabs(data()), (Tabs{InvTab::Ranged, InvTab::Skins}));
    progress.addRelic(items.relics().front().id);
    EXPECT_EQ(screens::inventoryTabs(data()), (Tabs{InvTab::Ranged, InvTab::Skins, InvTab::Items}));
    EXPECT_EQ(screens::inventoryEntries(InvTab::Items, data()).size(), 1u);
}

TEST_F(Inventory, EverythingUnlockedIsReportedOnlyWhenNothingIsMissing) {
    EXPECT_FALSE(screens::allContentUnlocked(data()));
    progress.abilities().unlock("sword");
    progress.abilities().unlock("boomerang");
    progress.abilities().unlock("doubleJump");
    for (const CosmeticDef& c : items.cosmetics())
        progress.addCosmetic(c.id);
    for (std::size_t i = 0; i + 1 < items.relics().size(); ++i)
        progress.addRelic(items.relics()[i].id);
    EXPECT_FALSE(screens::allContentUnlocked(data())) << "one relic missing";
    progress.addRelic(items.relics().back().id);
    EXPECT_TRUE(screens::allContentUnlocked(data()));
}

TEST_F(Inventory, OnlyOwnedSkinsAreListedAndWorn) {
    EXPECT_EQ(screens::inventoryEntries(InvTab::Skins, data()).size(), 1u);
    EXPECT_FALSE(screens::equipEntry(InvTab::Skins, {"jade", "Jade Fur", ""}, progress, weapons));
    progress.addCosmetic(items.cosmetics().front().id);
    EXPECT_TRUE(equip(InvTab::Skins, 1));
    EXPECT_EQ(progress.equippedCosmetic(), items.cosmetics().front().id);
    EXPECT_TRUE(equip(InvTab::Skins, 0));
    EXPECT_EQ(progress.equippedCosmetic(), "");
}

TEST_F(Inventory, MagicStartsEmpty) {
    EXPECT_TRUE(screens::inventoryEntries(InvTab::Magic, data()).empty());
}

TEST_F(Inventory, TheChosenWeaponIsSaved) {
    progress.abilities().unlock("sword");
    ASSERT_TRUE(equip(InvTab::Melee, 1));
    SaveData save;
    save.progress = progress;
    SaveFile(dir / "save.json").save(save);
    EXPECT_EQ(SaveFile(dir / "save.json").load().data.progress.equippedWeapons()[0], "other");
}

TEST_F(Inventory, UpAndDownWrapThroughTheEntriesAndBack) {
    EXPECT_EQ(screens::stepTabbedRow(0, -1, 3), 3);
    EXPECT_EQ(screens::stepTabbedRow(3, 1, 3), 0);
    EXPECT_EQ(screens::stepTabbedRow(6, 1, 3), 0) << "from a tab";
}

TEST_F(Inventory, LongListsScrollToTheSelection) {
    const auto rects = screens::inventoryHitRects(10, 9, 5);
    EXPECT_EQ(rects[0].w, 0.f);
    EXPECT_GT(rects[9].w, 0.f);
}
