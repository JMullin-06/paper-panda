#pragma once
#include "ui/Menu.hpp"

#include <string>
#include <vector>

// The pause menu (on the HUB and in a level) and the New Game confirmation.
namespace pp::screens {

enum class PauseAction {
    Resume,
    Restart,
    NewGame,
    Inventory,
    Settings,
    ReturnToHub,
    Quit
};

struct PauseEntry {
    PauseAction action;
    const char* label;
};

// The second form says whether to offer Quit; the first asks the platform.
std::vector<PauseEntry> pauseEntries(bool inLevel, bool canQuit);
std::vector<PauseEntry> pauseEntries(bool inLevel);
std::vector<MenuItem> pauseItems(bool inLevel);
// The row holding `action`, so returning from a sub-screen lands where you left (0 if absent).
int pauseRow(bool inLevel, PauseAction action);

enum NewGameRow { kNewGameCancel, kNewGameConfirm };
std::vector<MenuItem> newGameItems();
std::vector<std::string> newGameWarning();

} // namespace pp::screens
