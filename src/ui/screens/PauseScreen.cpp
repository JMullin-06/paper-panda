#include "ui/screens/PauseScreen.hpp"

#include "platform/Platform.hpp"

namespace pp::screens {

std::vector<PauseEntry> pauseEntries(bool inLevel, bool canQuit, bool canLogOut) {
    std::vector<PauseEntry> entries;
    if (inLevel) {
        entries = {{PauseAction::Resume, "Resume"},
                   {PauseAction::Restart, "Restart from checkpoint"},
                   {PauseAction::Inventory, "Inventory"},
                   {PauseAction::Settings, "Settings"},
                   {PauseAction::ReturnToHub, "Return to HUB"}};
    } else {
        entries = {{PauseAction::Resume, "Continue"},
                   {PauseAction::NewGame, "New Game"},
                   {PauseAction::Inventory, "Inventory"},
                   {PauseAction::Settings, "Settings"}};
        if (canQuit) entries.push_back({PauseAction::Quit, "Quit"});
    }
    if (canLogOut) entries.push_back({PauseAction::LogOut, "Log out"});
    return entries;
}

std::vector<PauseEntry> pauseEntries(bool inLevel) {
    return pauseEntries(inLevel, platform::canQuit());
}

std::vector<PauseEntry> pauseEntriesFor(bool inLevel, bool canLogOut) {
    return pauseEntries(inLevel, platform::canQuit(), canLogOut);
}

std::vector<MenuItem> pauseItems(bool inLevel, bool canLogOut) {
    std::vector<MenuItem> rows;
    for (const PauseEntry& e : pauseEntriesFor(inLevel, canLogOut))
        rows.push_back({e.label, "", true});
    return rows;
}

int pauseRow(bool inLevel, PauseAction action) {
    const std::vector<PauseEntry> entries = pauseEntries(inLevel);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].action == action)
            return static_cast<int>(i);
    }
    return 0;
}

std::vector<MenuItem> logOutItems() {
    return {{"Cancel", "", true}, {"Log out", "", true}};
}

std::vector<std::string> logOutWarning() {
    return {"Log out of this account?", "Your progress is saved first."};
}

std::vector<MenuItem> newGameItems() {
    return {{"Cancel", "", true}, {"Confirm", "", true}};
}

std::vector<std::string> newGameWarning() {
    return {"Your Adventure Mode progress will be reset:", "levels, map pieces, coins, relics,",
            "weapons and skins.", "Settings and controls are kept."};
}

} // namespace pp::screens
