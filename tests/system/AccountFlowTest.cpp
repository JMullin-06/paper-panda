// System: the real Game with accounts, from the login screen to the HUB.
#include "FakeAccountService.hpp"
#include "GameTestAccess.hpp"

#include <fstream>
#include <iterator>

using namespace pp;
using State = GameTestAccess::State;
using FormAction = account::Action;

class AccountFlow : public ::testing::Test {
  protected:
    test::TempDir dir;
    test::FakeAccountService service;
    GameTestAccess g{dir / "save.json", platform::browserRules(), nullptr, nullptr, &service};

    void SetUp() override { // nobody is logged in
        service.answer(account::Outcome::NoSession);
        g.tick();
    }
};

// A save with something in it, written as an earlier visit would have.
void writeSave(const std::filesystem::path& path) {
    SaveData data;
    data.progress.restoreCoins(42);
    data.settings.masterVolume = 0.3f;
    SaveFile{path}.save(data);
}

std::string contents(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

TEST_F(AccountFlow, OpensOnTheLoginScreenAndStaysThere) {
    EXPECT_EQ(g.state(), State::Login);
    EXPECT_TRUE(service.visible);
    for (const SDL_Scancode key :
         {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN, SDL_SCANCODE_E, SDL_SCANCODE_D}) {
        g.key(key);
    }
    g.windowEvent(SDL_EVENT_WINDOW_HIDDEN);
    g.tick(600);
    EXPECT_EQ(g.state(), State::Login);
    EXPECT_FALSE(std::filesystem::exists(dir / "save.json"));
}

TEST_F(AccountFlow, MovesBetweenTheTwoForms) {
    service.choose(FormAction::Type::ShowRegister);
    g.tick();
    EXPECT_EQ(g.state(), State::Register);
    service.choose(FormAction::Type::ShowLogin);
    g.tick();
    EXPECT_EQ(g.state(), State::Login);
}

TEST_F(AccountFlow, EntersTheHubOnlyOnSuccess) {
    service.press();
    g.tick();
    service.answer(account::Outcome::BadCredentials);
    g.tick();
    EXPECT_EQ(g.state(), State::Login);
    service.press();
    g.tick(60);
    EXPECT_EQ(g.state(), State::Login);
    service.answer(account::Outcome::SignedIn);
    g.tick();
    EXPECT_EQ(g.state(), State::Hub);
    EXPECT_FALSE(service.visible);
    g.tick(60);
    EXPECT_FALSE(service.visible);
}

class StartupFlow : public ::testing::Test {
  protected:
    test::TempDir dir;
    std::filesystem::path save = dir / "save.json";
    test::FakeAccountService service;
    std::unique_ptr<GameTestAccess> g;

    void start() {
        g = std::make_unique<GameTestAccess>(save, platform::browserRules(), nullptr, nullptr, &service);
    }
    void answer(account::Outcome outcome, std::string name = "") {
        service.answer(outcome, 0, std::move(name));
        g->tick();
    }
};

TEST_F(StartupFlow, NothingIsReadOrWrittenBeforeSigningIn) {
    writeSave(save);
    const std::string before = contents(save);
    start();
    for (const account::Outcome outcome : {account::Outcome::Unreachable, account::Outcome::NoSession}) {
        g->key(SDL_SCANCODE_F11); // changes a setting, which must not be written either
        g->flush();               // what a hidden or closing tab does
        g->tick(300);
        EXPECT_EQ(g->progress().coins(), 0);
        EXPECT_EQ(contents(save), before);
        answer(outcome);
        if (outcome == account::Outcome::Unreachable) {
            service.press();
            g->tick();
        }
    }
    service.press();
    g->tick();
    answer(account::Outcome::SignedIn);
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 42);
}

TEST_F(StartupFlow, ADamagedSaveIsLeftAloneUntilSigningIn) {
    std::ofstream(save) << "not a save";
    start();
    g->tick(60);
    EXPECT_EQ(contents(save), "not a save");
}

TEST_F(StartupFlow, AKeptSessionGoesStraightToTheHubWithTheSave) {
    writeSave(save);
    start();
    EXPECT_EQ(g->state(), State::SessionCheck);
    answer(account::Outcome::SignedIn, "Panda_1");
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 42);
    EXPECT_FALSE(service.visible);
    EXPECT_TRUE(service.sent.empty());
}

TEST_F(StartupFlow, AnOfflineStartCanBeRetried) {
    start();
    answer(account::Outcome::Unreachable);
    EXPECT_EQ(g->state(), State::SessionCheck);
    g->tick(600);
    EXPECT_EQ(g->state(), State::SessionCheck);
    service.press();
    g->tick();
    EXPECT_EQ(service.checks, 2);
    answer(account::Outcome::SignedIn);
    EXPECT_EQ(g->state(), State::Hub);
}

TEST_F(StartupFlow, AnotherTabKeepsTheGameShut) {
    writeSave(save);
    start();
    answer(account::Outcome::OtherTab);
    service.press();
    g->tick(120);
    EXPECT_EQ(g->state(), State::SessionCheck);
    EXPECT_EQ(g->progress().coins(), 0);
}
