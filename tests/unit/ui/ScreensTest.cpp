#include "ui/screens/ShopScreen.hpp"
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

using screens::ShopSection;
using screens::ShopState;

TEST_F(ShopScreen, BuyingSpendsCoinsOnceAndRefusesWithoutThem) {
    const auto entry = [&] {
        return screens::shopEntries(ShopSection::Melee, progress, items).at(0);
    };
    const int firstPrice = items.upgrades().front().prices.front();
    EXPECT_EQ(entry().state, ShopState::Unaffordable);
    EXPECT_FALSE(screens::buy(entry(), progress, items).bought);
    progress.restoreCoins(firstPrice);
    EXPECT_EQ(entry().state, ShopState::Available);
    EXPECT_TRUE(screens::buy(entry(), progress, items).bought);
    EXPECT_EQ(progress.coins(), 0);
    EXPECT_EQ(progress.upgradeLevel(items.upgrades().front().id), 1);
}

TEST_F(ShopScreen, EveryPurchaseIsListedInExactlyOneSection) {
    std::size_t listed = 0;
    for (int i = 0; i < screens::kShopSections; ++i)
        listed += screens::shopEntries(static_cast<ShopSection>(i), progress, items).size();
    EXPECT_EQ(listed, items.upgrades().size() + items.cosmetics().size() + 1); // and default fur
    EXPECT_TRUE(screens::shopEntries(ShopSection::Magic, progress, items).empty());
    EXPECT_TRUE(screens::shopEntries(ShopSection::Items, progress, items).empty());
}

TEST_F(ShopScreen, SkinsShowWhetherTheyAreEquippedOwnedOrForSale) {
    const auto skins = [&] { return screens::shopEntries(ShopSection::Skins, progress, items); };
    EXPECT_EQ(skins()[0].state, ShopState::Equipped);
    EXPECT_EQ(skins()[1].cost, items.cosmetics().front().price);
    progress.addCosmetic(items.cosmetics().front().id);
    EXPECT_EQ(skins()[1].state, ShopState::Owned);
    EXPECT_EQ(skins()[1].cost, 0);
    EXPECT_FALSE(screens::buy(skins()[1], progress, items).bought);
    progress.equipCosmetic(items.cosmetics().front().id);
    EXPECT_EQ(skins()[1].state, ShopState::Equipped);
    EXPECT_EQ(skins()[0].state, ShopState::Owned);
}

TEST_F(ShopScreen, TheBackRowSellsNothing) {
    const auto entries = screens::shopEntries(ShopSection::Skins, progress, items);
    const auto rows = screens::shopMenu(ShopSection::Skins, progress, items);
    EXPECT_EQ(rows.at(entries.size()).label, "Back"); // past the entries, so nothing to buy
    EXPECT_EQ(
        screens::shopDetail(ShopSection::Skins, static_cast<int>(entries.size()), progress, items),
        std::vector<std::string>{"You have 0 coins."});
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
