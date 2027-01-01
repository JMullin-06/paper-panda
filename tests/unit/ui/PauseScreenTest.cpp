// Unit: what the pause menu and the New Game confirmation offer.
#include "ui/screens/PauseScreen.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace pp;
using screens::PauseAction;

namespace {

std::vector<std::string> labels(const std::vector<MenuItem>& items) {
    std::vector<std::string> out;
    for (const MenuItem& i : items)
        out.push_back(i.label);
    return out;
}

} // namespace

TEST(PauseScreen, TheHubMenuHasTheFourOptionsPlusQuit) {
    EXPECT_EQ(labels(screens::pauseItems(false)),
              (std::vector<std::string>{"Continue", "New Game", "Inventory", "Settings", "Quit"}));
}

TEST(PauseScreen, WhereTheGameCannotCloseTheHubMenuHasNoQuit) {
    std::vector<std::string> rows;
    for (const auto& entry : screens::pauseEntries(false, false)) rows.emplace_back(entry.label);
    EXPECT_EQ(rows,
              (std::vector<std::string>{"Continue", "New Game", "Inventory", "Settings"}));
}

TEST(PauseScreen, TheLevelMenuCannotStartANewGame) {
    for (const auto& e : screens::pauseEntries(true))
        EXPECT_NE(e.action, PauseAction::NewGame);
    EXPECT_EQ(labels(screens::pauseItems(true)).back(), "Return to HUB");
}

TEST(PauseScreen, RowsAreFoundByAction) {
    EXPECT_EQ(screens::pauseRow(false, PauseAction::Settings), 3);
    EXPECT_EQ(screens::pauseRow(true, PauseAction::Inventory), 2);
    EXPECT_EQ(screens::pauseRow(true, PauseAction::Quit), 0) << "absent: the first row";
}

TEST(PauseScreen, NewGameOffersCancelFirst) {
    EXPECT_EQ(labels(screens::newGameItems()), (std::vector<std::string>{"Cancel", "Confirm"}));
    EXPECT_FALSE(screens::newGameWarning().empty());
}

TEST(PauseScreen, WithAccountsLogOutIsLastOnBothMenus) {
    for (const bool inLevel : {false, true}) {
        EXPECT_EQ(screens::pauseEntries(inLevel, false, true).back().action, screens::PauseAction::LogOut);
        for (const auto& e : screens::pauseEntries(inLevel))
            EXPECT_NE(e.action, screens::PauseAction::LogOut);
    }
}
