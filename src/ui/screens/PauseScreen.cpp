#include "ui/screens/PauseScreen.hpp"

namespace pp::screens {

std::vector<PauseEntry> pauseEntries(bool inLevel) {
    if (inLevel) {
        return {{PauseAction::Resume, "Resume"},
                {PauseAction::Restart, "Restart from checkpoint"},
                {PauseAction::Inventory, "Inventory"},
                {PauseAction::Settings, "Settings"},
                {PauseAction::ReturnToHub, "Return to HUB"}};
    }
    return {{PauseAction::Resume, "Continue"},
            {PauseAction::NewGame, "New Game"},
            {PauseAction::Inventory, "Inventory"},
            {PauseAction::Settings, "Settings"},
            {PauseAction::SetSail, "Set sail"},
            {PauseAction::Quit, "Quit"}};
}

std::vector<MenuItem> pauseItems(bool inLevel) {
    std::vector<MenuItem> rows;
    for (const PauseEntry& e : pauseEntries(inLevel))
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

std::vector<MenuItem> newGameItems() {
    return {{"Cancel", "", true}, {"Confirm", "", true}};
}

std::vector<std::string> newGameWarning() {
    return {"Your Adventure Mode progress will be reset:", "levels, map pieces, coins, relics,",
            "weapons and skins.", "Settings and controls are kept."};
}

} // namespace pp::screens
