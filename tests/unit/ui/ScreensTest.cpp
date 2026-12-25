#include "ui/screens/InventoryScreens.hpp"
#include "ui/screens/SettingsScreens.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

namespace pp {
namespace {

class ShopScreen : public ::testing::Test {
  protected:
    ItemDatabase items = ItemDatabase::load(test::assetPath("data/items.json"));
    ProgressState progress;
};

TEST_F(ShopScreen, BuyingSpendsCoinsOnceAndRefusesWithoutThem) {
    const int firstPrice = items.upgrades().front().prices.front();
    EXPECT_FALSE(screens::buy(0, progress, items).bought);
    progress.restoreCoins(firstPrice);
    EXPECT_TRUE(screens::buy(0, progress, items).bought);
    EXPECT_EQ(progress.coins(), 0);
    EXPECT_EQ(progress.upgradeLevel(items.upgrades().front().id), 1);
}

TEST_F(ShopScreen, TheBackRowSellsNothing) {
    const int back = static_cast<int>(screens::shopItems(progress, items).size()) - 1;
    EXPECT_TRUE(screens::buy(back, progress, items).message.empty());
}

TEST_F(ShopScreen, OnlyOwnedFursCanBeEquipped) {
    progress.addCosmetic("jade");
    EXPECT_TRUE(screens::equipCosmeticRow(1, progress, items));
    EXPECT_EQ(progress.equippedCosmetic(), "jade");
    EXPECT_FALSE(screens::equipCosmeticRow(2, progress, items)) << "that row is Back";
    EXPECT_TRUE(screens::equipCosmeticRow(0, progress, items));
    EXPECT_EQ(progress.equippedCosmetic(), "");
}

TEST(SettingsScreen, AdjustingReportsWhatMustBeApplied) {
    Settings s;
    s.masterVolume = 0.5f;
    EXPECT_EQ(screens::adjustSetting(s, screens::kRowMaster, 1, false), screens::SettingsEffect::Volume);
    EXPECT_FLOAT_EQ(s.masterVolume, 0.6f);
    EXPECT_EQ(screens::adjustSetting(s, screens::kRowMaster, 0, true), screens::SettingsEffect::None);
    s.fullscreen = true;
    EXPECT_EQ(screens::adjustSetting(s, screens::kRowSize, 1, false), screens::SettingsEffect::None);
    EXPECT_EQ(screens::adjustSetting(s, screens::kRowBack, 0, true), screens::SettingsEffect::Back);
}

} // namespace
} // namespace pp
