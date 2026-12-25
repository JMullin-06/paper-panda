#include "ui/screens/SettingsScreens.hpp"

#include "ui/screens/ScreenText.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

namespace pp::screens {

namespace {

constexpr std::array<std::pair<int, int>, 4> kWindowSizes = {
    {{960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}}};

std::string percent(float v) {
    return "< " + std::to_string(static_cast<int>(std::lround(v * 100.f))) + "% >";
}

} // namespace

std::vector<MenuItem> settingsItems(const Settings& s) {
    const std::string size = std::to_string(s.windowWidth) + "x" + std::to_string(s.windowHeight);
    return {{"Master volume", percent(s.masterVolume), true},
            {"Music volume", percent(s.musicVolume), true},
            {"SFX volume", percent(s.sfxVolume), true},
            {"Fullscreen", s.fullscreen ? "< ON >" : "< OFF >", true},
            {"Window size", "< " + size + " >", !s.fullscreen},
            {"VSync", s.vsync ? "< ON >" : "< OFF >", true},
            {"Pixel scaling", s.integerScaling ? "< INTEGER >" : "< FIT >", true},
            {"Controls", "", true},
            {"Back", "", true}};
}

std::vector<MenuItem> controlsItems(const InputManager& input, std::optional<Action> waiting) {
    std::vector<MenuItem> rows;
    for (std::size_t i = 0; i < kActionCount; ++i) {
        const Action a = static_cast<Action>(i);
        rows.push_back(
            {actionLabel(a), waiting == a ? "press a key..." : bindingList(input.bindings(a)), true});
    }
    rows.push_back({"Reset to defaults", "", true});
    rows.push_back({"Back", "", true});
    return rows;
}

SettingsEffect adjustSetting(Settings& settings, int row, int dir, bool confirm) {
    const bool flip = dir != 0 || confirm;
    const auto volume = [&](float& v) {
        if (dir == 0)
            return SettingsEffect::None;
        v = std::clamp(std::round((v + static_cast<float>(dir) * 0.1f) * 10.f) / 10.f, 0.f, 1.f);
        return SettingsEffect::Volume;
    };
    const auto toggle = [&](bool& value) {
        if (!flip)
            return SettingsEffect::None;
        value = !value;
        return SettingsEffect::Display;
    };

    switch (row) {
    case kRowMaster: return volume(settings.masterVolume);
    case kRowMusic: return volume(settings.musicVolume);
    case kRowSfx: return volume(settings.sfxVolume);
    case kRowFullscreen: return toggle(settings.fullscreen);
    case kRowVsync: return toggle(settings.vsync);
    case kRowScaling: return toggle(settings.integerScaling);
    case kRowSize: {
        if (dir == 0 || settings.fullscreen)
            return SettingsEffect::None;
        // Find the nearest preset to the current width, then step from there.
        std::size_t best = 0;
        int bestDiff = INT_MAX;
        for (std::size_t i = 0; i < kWindowSizes.size(); ++i) {
            const int diff = std::abs(kWindowSizes[i].first - settings.windowWidth);
            if (diff < bestDiff) {
                bestDiff = diff;
                best = i;
            }
        }
        const int next = std::clamp(static_cast<int>(best) + dir, 0, static_cast<int>(kWindowSizes.size()) - 1);
        settings.windowWidth = kWindowSizes[static_cast<std::size_t>(next)].first;
        settings.windowHeight = kWindowSizes[static_cast<std::size_t>(next)].second;
        return SettingsEffect::Display;
    }
    case kRowControls: return confirm ? SettingsEffect::OpenControls : SettingsEffect::None;
    case kRowBack: return confirm ? SettingsEffect::Back : SettingsEffect::None;
    default: return SettingsEffect::None;
    }
}

} // namespace pp::screens
