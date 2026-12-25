#pragma once
#include "input/InputManager.hpp"
#include "settings/Settings.hpp"
#include "ui/Menu.hpp"

#include <optional>
#include <vector>

// The settings and controls screens.
namespace pp::screens {

// Rows of the settings menu.
enum SettingsRow {
    kRowMaster,
    kRowMusic,
    kRowSfx,
    kRowFullscreen,
    kRowSize,
    kRowVsync,
    kRowScaling,
    kRowControls,
    kRowBack
};

std::vector<MenuItem> settingsItems(const Settings& settings);
// One row per action, then "Reset to defaults" and "Back". `waiting`: the action being rebound.
std::vector<MenuItem> controlsItems(const InputManager& input, std::optional<Action> waiting);

enum class SettingsEffect { None, Volume, Display, OpenControls, Back };
// Applies a left/right step (`dir`) or a confirm on `row` and says what Game has to do next.
SettingsEffect adjustSetting(Settings& settings, int row, int dir, bool confirm);

} // namespace pp::screens
