// System: the real Game with accounts, from the login screen to the HUB.
#include "FakeAccountService.hpp"
#include "GameTestAccess.hpp"

using namespace pp;
using State = GameTestAccess::State;
using FormAction = account::Action;

class AccountFlow : public ::testing::Test {
  protected:
    test::TempDir dir;
    test::FakeAccountService service;
    GameTestAccess g{dir / "save.json", platform::browserRules(), nullptr, nullptr, &service};
};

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
