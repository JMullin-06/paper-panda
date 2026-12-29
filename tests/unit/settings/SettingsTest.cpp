#include "settings/Settings.hpp"

#include "ui/screens/SettingsScreens.hpp"

#include <gtest/gtest.h>
#include <ostream>

using pp::Settings;

TEST(Settings, DefaultsAreAlreadySane) {
    Settings s;
    const Settings before = s;
    s.sanitize();
    EXPECT_EQ(s.masterVolume, before.masterVolume);
    EXPECT_EQ(s.windowWidth, before.windowWidth);
    EXPECT_EQ(s.windowHeight, before.windowHeight);
}

struct VolumeCase { float in, expected; };
void PrintTo(const VolumeCase& c, std::ostream* os) { *os << "in_" << c.in; }
class SanitizeVolume : public ::testing::TestWithParam<VolumeCase> {};

TEST_P(SanitizeVolume, ClampsEveryVolumeToUnitRange) {
    Settings s;
    s.masterVolume = s.musicVolume = s.sfxVolume = GetParam().in;
    s.sanitize();
    EXPECT_FLOAT_EQ(s.masterVolume, GetParam().expected);
    EXPECT_FLOAT_EQ(s.musicVolume, GetParam().expected);
    EXPECT_FLOAT_EQ(s.sfxVolume, GetParam().expected);
}

INSTANTIATE_TEST_SUITE_P(Boundaries, SanitizeVolume,
                         ::testing::Values(VolumeCase{-100.f, 0.f}, VolumeCase{-0.0001f, 0.f},
                                           VolumeCase{0.f, 0.f}, VolumeCase{0.5f, 0.5f},
                                           VolumeCase{1.f, 1.f}, VolumeCase{1.0001f, 1.f},
                                           VolumeCase{42.f, 1.f}));

struct SizeCase { int w, h, expectedW, expectedH; };
void PrintTo(const SizeCase& c, std::ostream* os) { *os << c.w << "x" << c.h; }
class SanitizeWindow : public ::testing::TestWithParam<SizeCase> {};

TEST_P(SanitizeWindow, ClampsWindowSize) {
    Settings s;
    s.windowWidth = GetParam().w;
    s.windowHeight = GetParam().h;
    s.sanitize();
    EXPECT_EQ(s.windowWidth, GetParam().expectedW);
    EXPECT_EQ(s.windowHeight, GetParam().expectedH);
}

INSTANTIATE_TEST_SUITE_P(Boundaries, SanitizeWindow,
                         ::testing::Values(SizeCase{0, 0, 640, 360}, SizeCase{-5, -5, 640, 360},
                                           SizeCase{639, 359, 640, 360}, SizeCase{640, 360, 640, 360},
                                           SizeCase{641, 361, 641, 361}, SizeCase{7680, 4320, 7680, 4320},
                                           SizeCase{7681, 4321, 7680, 4320},
                                           SizeCase{2000000000, 2000000000, 7680, 4320}));

TEST(Settings, SanitizeLeavesFlagsAlone) {
    Settings s;
    s.fullscreen = true;
    s.vsync = false;
    s.integerScaling = true;
    s.windowWidth = -1;
    s.sanitize();
    EXPECT_TRUE(s.fullscreen);
    EXPECT_FALSE(s.vsync);
    EXPECT_TRUE(s.integerScaling);
}

TEST(SettingsRows, APageOwnedWindowHasNoSizeOrVsyncRow) {
    namespace sc = pp::screens;
    EXPECT_EQ(sc::settingsRows(true).size(), 9u);
    EXPECT_EQ(sc::settingsRows(false),
              (std::vector<sc::SettingsRow>{sc::kRowMaster, sc::kRowMusic, sc::kRowSfx,
                                            sc::kRowFullscreen, sc::kRowScaling, sc::kRowControls,
                                            sc::kRowBack}));
    EXPECT_EQ(sc::settingsItems(pp::Settings{}, false).size(), 7u);
    EXPECT_EQ(sc::settingsIndex(sc::kRowControls, true), 7);
    EXPECT_EQ(sc::settingsIndex(sc::kRowControls, false), 5);
}
