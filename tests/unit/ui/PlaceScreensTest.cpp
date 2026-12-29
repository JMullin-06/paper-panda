// Unit: what the Colosseum and the Ancient Shrine show.
#include "ui/screens/PlaceScreens.hpp"

#include "TestSupport.hpp"
#include "hub/Interaction.hpp"

#include <cctype>
#include <gtest/gtest.h>
#include <string>

using namespace pp;

TEST(PlaceScreens, TheColosseumOpensAfterTheSecondIsland) {
    const WorldDatabase worlds = WorldDatabase::load(test::assetPath("data/worlds.json"));
    ProgressState progress;
    progress.addMapPiece(worlds.worlds()[1].mapPiece);
    EXPECT_FALSE(screens::colosseumOpen(progress, worlds));
    progress.addMapPiece(worlds.worlds()[2].mapPiece);
    EXPECT_TRUE(screens::colosseumOpen(progress, worlds));
}

TEST(PlaceScreens, TheAncientShrineShowsTheBalanceAndTheCollection) {
    ProgressState progress;
    progress.addRelic("jade_charm");
    progress.addRelic("master_seal");
    ASSERT_TRUE(progress.spendRelics(1));
    const auto lines = screens::ancientLines(progress);
    EXPECT_EQ(lines[0], "Relics to offer: 1");
    EXPECT_EQ(lines[1], "Relics found: 2");
}

TEST(PlaceScreens, TheShrineIsAlwaysCalledTheAncientShrine) {
    std::vector<std::string> shown = screens::ancientLines(ProgressState{});
    shown.push_back(screens::kAncientShrineTitle);
    for (const hub::Place place : hub::kPlaces)
        shown.push_back(hub::actionText(place));
    for (std::string text : shown) {
        for (char& c : text)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (auto at = text.find("ancient"); at != std::string::npos;
             at = text.find("ancient", at + 1))
            EXPECT_EQ(text.substr(at, 14), "ancient shrine") << text;
    }
    EXPECT_STREQ(screens::kAncientShrineTitle, "ANCIENT SHRINE");
    EXPECT_STREQ(hub::actionText(hub::Place::Ancient), "consult the Ancient Shrine");
}
