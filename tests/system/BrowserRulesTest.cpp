// System: losing focus or visibility, and the real Game under the browser's rules.
#include "GameTestAccess.hpp"

#include "ui/screens/SettingsScreens.hpp"

using namespace pp;
using State = GameTestAccess::State;

class Focus : public ::testing::Test {
  protected:
    test::TempDir dir;
    GameTestAccess g{dir / "save.json"};
};

class BrowserRules : public ::testing::Test {
  protected:
    test::TempDir dir;
    GameTestAccess g{dir / "save.json", platform::browserRules()};

    void openSettings() {
        g.key(SDL_SCANCODE_ESCAPE);
        g.click("Settings");
        ASSERT_EQ(g.state(), State::Settings);
    }
    void captureJump() {
        openSettings();
        g.click("Controls");
        g.click("Jump");
        ASSERT_TRUE(g.capturing());
    }
    bool jumpIs(SDL_Scancode sc) {
        return g.input().bindings(Action::Jump) == std::vector<Binding>{Binding::key(sc)};
    }
};

TEST_F(Focus, HidingOrLeavingTheWindowPausesALevel) {
    for (const Uint32 type : {SDL_EVENT_WINDOW_HIDDEN, SDL_EVENT_WINDOW_FOCUS_LOST}) {
        g.startFirstLevel();
        g.windowEvent(type);
        EXPECT_EQ(g.state(), State::Paused) << type;
        g.key(SDL_SCANCODE_ESCAPE);
        EXPECT_EQ(g.state(), State::Playing);
    }
}

TEST_F(Focus, TheHubHasNothingToPause) {
    g.windowEvent(SDL_EVENT_WINDOW_HIDDEN);
    EXPECT_EQ(g.state(), State::Hub);
}

TEST_F(Focus, HidingReleasesHeldKeys) {
    g.press(SDL_SCANCODE_D, true);
    ASSERT_TRUE(g.input().down(Action::MoveRight));
    g.windowEvent(SDL_EVENT_WINDOW_HIDDEN);
    EXPECT_FALSE(g.input().down(Action::MoveRight));
}

TEST_F(Focus, TimeSpentHiddenIsNotReplayed) {
    g.setBacklog(0.25);
    SDL_Event e{};
    e.type = SDL_EVENT_WINDOW_SHOWN;
    SDL_PushEvent(&e);
    g.handleEventsOnly();
    EXPECT_EQ(g.backlog(), 0.0);
}

TEST_F(Focus, TheDesktopHasNoSecondPauseKey) {
    g.key(SDL_SCANCODE_P);
    EXPECT_EQ(g.state(), State::Hub);
}

TEST_F(BrowserRules, PPausesAndGoesBackLikeEscape) {
    g.key(SDL_SCANCODE_P);
    EXPECT_EQ(g.state(), State::Paused);
    g.key(SDL_SCANCODE_P);
    EXPECT_EQ(g.state(), State::Hub);
    g.startFirstLevel();
    g.key(SDL_SCANCODE_P);
    EXPECT_EQ(g.state(), State::Paused);
    g.key(SDL_SCANCODE_P);
    EXPECT_EQ(g.state(), State::Playing);
}

TEST_F(BrowserRules, PStopsPausingOnceThePlayerGivesItAJob) {
    g.input().rebind(Action::Jump, Binding::key(SDL_SCANCODE_P));
    g.key(SDL_SCANCODE_P);
    EXPECT_EQ(g.state(), State::Hub);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.state(), State::Paused);
}

TEST_F(BrowserRules, SettingsOffersNeitherWindowSizeNorVsync) {
    openSettings();
    EXPECT_FALSE(g.hasRow("Window size"));
    EXPECT_FALSE(g.hasRow("VSync"));
    g.click("Pixel scaling"); // the rows below the hidden ones still do their own job
    EXPECT_TRUE(g.settings().integerScaling);
    EXPECT_EQ(g.label(), "Pixel scaling");
    EXPECT_TRUE(g.settings().vsync);
    g.click("Controls");
    EXPECT_EQ(g.state(), State::Controls);
    g.key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g.label(), "Controls");
    g.click("Back");
    EXPECT_EQ(g.state(), State::Paused);
}

TEST_F(BrowserRules, TheWindowBelongsToThePage) {
    EXPECT_TRUE(g.windowFlags() & SDL_WINDOW_HIGH_PIXEL_DENSITY);
    EXPECT_EQ(g.minimumWindow().x, 0);
    g.resize(800, 700);
    g.settings().windowWidth = 1600;
    g.settings().windowHeight = 900;
    openSettings();
    g.click("Pixel scaling"); // re-applies the display settings
    EXPECT_EQ(g.windowSize().x, 800);
    EXPECT_EQ(g.windowSize().y, 700);
    g.save();
    EXPECT_EQ(g.settings().windowWidth, 1600) << "the desktop's window size is kept";
}

TEST_F(BrowserRules, IntegerScalingFallsBackToFitOnASmallCanvas) {
    g.useIntegerScaling(true);
    EXPECT_EQ(g.presentation(), SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    g.resize(400, 300);
    EXPECT_EQ(g.presentation(), SDL_LOGICAL_PRESENTATION_LETTERBOX);
    g.resize(1280, 720);
    EXPECT_EQ(g.presentation(), SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
}

TEST_F(BrowserRules, BrowserKeysAreRefusedAndTheCaptureKeepsWaiting) {
    captureJump();
    for (const SDL_Scancode sc : {SDL_SCANCODE_LCTRL, SDL_SCANCODE_RALT, SDL_SCANCODE_LGUI,
                                  SDL_SCANCODE_F5}) {
        g.key(sc);
        EXPECT_TRUE(g.capturing()) << sc;
        EXPECT_TRUE(jumpIs(SDL_SCANCODE_SPACE)) << sc;
    }
    EXPECT_EQ(g.message(), "The browser uses that key. Pick another.");
    g.key(SDL_SCANCODE_K);
    EXPECT_FALSE(g.capturing());
    EXPECT_TRUE(jumpIs(SDL_SCANCODE_K));
}

// Not a fixture test: only one Game can be alive at a time.
TEST(BrowserSaves, ASavedBrowserKeyGoesBackToTheDefault) {
    test::TempDir dir;
    {
        GameTestAccess desktop{dir / "save.json"};
        desktop.input().rebind(Action::Jump, Binding::key(SDL_SCANCODE_LCTRL));
        desktop.save();
    }
    GameTestAccess web{dir / "save.json", platform::browserRules()};
    EXPECT_EQ(web.input().bindings(Action::Jump),
              std::vector<Binding>{Binding::key(SDL_SCANCODE_SPACE)});
}

namespace {
// The browser answers a fullscreen request later, so the test decides when.
struct FakePage : platform::PageScreen {
    bool full = false;
    int requests = 0;
    bool wanted = false;
    bool fullscreen() const override { return full; }
    void setFullscreen(bool on) override {
        ++requests;
        wanted = on;
    }
};
} // namespace

class BrowserFullscreen : public ::testing::Test {
  protected:
    test::TempDir dir;
    FakePage page;
    GameTestAccess g{dir / "save.json", platform::browserRules(), nullptr, &page};

    void openSettings() {
        g.key(SDL_SCANCODE_ESCAPE);
        g.click("Settings");
        ASSERT_EQ(g.state(), State::Settings);
    }
    std::string fullscreenRow() {
        for (const auto& row : g.rows())
            if (row.label == "Fullscreen") return row.status;
        return "";
    }
};

TEST_F(BrowserFullscreen, TheMenuRowAsksThePageAndShowsItsAnswer) {
    openSettings();
    g.click("Fullscreen");
    EXPECT_EQ(page.requests, 1);
    EXPECT_TRUE(page.wanted);
    EXPECT_EQ(fullscreenRow(), "< OFF >") << "the browser has not answered";
    page.full = true;
    g.tick();
    EXPECT_EQ(fullscreenRow(), "< ON >");
    EXPECT_EQ(g.label(), "Fullscreen");
    page.full = false; // Escape, or the page's button
    g.tick();
    EXPECT_EQ(fullscreenRow(), "< OFF >");
}

TEST_F(BrowserFullscreen, F11AsksThePage) {
    g.key(SDL_SCANCODE_F11);
    EXPECT_EQ(page.requests, 1);
    EXPECT_TRUE(page.wanted);
    page.full = true;
    g.key(SDL_SCANCODE_F11);
    EXPECT_FALSE(page.wanted);
}

TEST_F(BrowserFullscreen, TheDesktopChoiceIsLeftAlone) {
    g.settings().fullscreen = true; // as a desktop save would have it
    openSettings();
    EXPECT_EQ(fullscreenRow(), "< OFF >");
    g.click("Fullscreen");
    g.key(SDL_SCANCODE_F11);
    EXPECT_TRUE(g.settings().fullscreen);
}
