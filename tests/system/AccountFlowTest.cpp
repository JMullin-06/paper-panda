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

std::string cloudSave(int coins) {
    SaveData data;
    data.progress.restoreCoins(coins);
    return SaveFile::serialize(data);
}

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
    g.tick(2); // one for the login, one for the save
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
    service.save() = {1, cloudSave(7)};
    answer(account::Outcome::SignedIn);
    g->tick(2);
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 7);
    EXPECT_EQ(contents(save), before); // the anonymous save is left alone
}

TEST_F(StartupFlow, ADamagedSaveIsLeftAloneUntilSigningIn) {
    std::ofstream(save) << "not a save";
    start();
    g->tick(60);
    EXPECT_EQ(contents(save), "not a save");
}

TEST_F(StartupFlow, AKeptSessionGoesStraightToTheHubWithTheSave) {
    service.save() = {1, cloudSave(42)};
    start();
    EXPECT_EQ(g->state(), State::SessionCheck);
    answer(account::Outcome::SignedIn, "Panda_1");
    g->tick(2);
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
    g->tick(2);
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

class CloudFlow : public StartupFlow {
  protected:
    using Fake = test::FakeAccountService;
    void signIn() {
        if (!g)
            start();
        answer(account::Outcome::SignedIn, "Panda_1");
        g->tick(2);
    }
    void choose(int button) { // on a cloud page
        if (button == 1)
            g->key(SDL_SCANCODE_DOWN);
        g->key(SDL_SCANCODE_RETURN);
        g->tick(2);
    }
    void earn(int coins) {
        g->progress().restoreCoins(coins);
        g->markUnsaved();
        g->flush();
    }
    int cloudCoins() {
        return SaveFile::parse(service.save().data).value().progress.coins();
    }
};

TEST_F(CloudFlow, ProgressIsUploadedAndComesBack) {
    signIn();
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_TRUE(service.puts.empty()); // nothing has changed
    earn(5);
    g->tick(2);
    EXPECT_EQ(cloudCoins(), 5);
    EXPECT_TRUE(service.puts.back().keepalive);
    g.reset();
    signIn();
    EXPECT_EQ(g->progress().coins(), 5);
}

TEST_F(CloudFlow, AFailedLoadWaitsForTryAgain) {
    service.save() = {1, cloudSave(9)};
    service.down = true;
    signIn();
    g->tick(600);
    EXPECT_EQ(g->state(), State::CloudLoad);
    EXPECT_TRUE(service.puts.empty());
    service.down = false;
    choose(0);
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 9);
}

TEST_F(CloudFlow, ASaveThatCannotBeReadIsNeverOverwritten) {
    service.save() = {4, R"({"version":99,"progress":{}})"};
    signIn();
    g->flush();
    g->tick(600);
    EXPECT_EQ(g->state(), State::CloudLoad);
    EXPECT_TRUE(service.puts.empty());
}

TEST_F(CloudFlow, ChangesMadeOfflineSurviveARestart) {
    signIn();
    service.down = true;
    earn(11);
    g.reset();
    service.down = false;
    signIn();
    EXPECT_EQ(g->progress().coins(), 11);
    g->tick(2);
    EXPECT_EQ(cloudCoins(), 11);
}

TEST_F(CloudFlow, AConflictAsksAndCanTakeTheCloudSave) {
    signIn();
    service.down = true;
    earn(11);
    g.reset();
    service.down = false;
    service.elsewhere(cloudSave(20));
    signIn();
    EXPECT_EQ(g->state(), State::SaveConflict);
    g->key(SDL_SCANCODE_ESCAPE);
    g->tick(60);
    EXPECT_EQ(g->state(), State::SaveConflict);
    choose(0);
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 20);
    EXPECT_EQ(cloudCoins(), 20);
}

TEST_F(CloudFlow, AConflictDuringPlayCanKeepThisDevices) {
    signIn();
    service.elsewhere(cloudSave(20));
    earn(11);
    g->tick(3);
    EXPECT_EQ(g->state(), State::SaveConflict);
    choose(1);
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 11);
    EXPECT_EQ(cloudCoins(), 11);
    EXPECT_EQ(SaveFile::parse(service.save().preserved).value().progress.coins(), 20);
}

TEST_F(CloudFlow, AnEndedLoginAsksAgainAndUploadsOnlyForTheSameAccount) {
    signIn();
    service.signedOut = true;
    earn(11);
    g->tick(3);
    EXPECT_EQ(g->state(), State::SessionCheck);
    EXPECT_EQ(g->progress().coins(), 0);
    answer(account::Outcome::NoSession);
    EXPECT_EQ(g->state(), State::Login);

    service.signedOut = false;
    service.account = Fake::kOtherAccount; // somebody else logs in first
    service.press();
    g->tick();
    signIn();
    EXPECT_EQ(g->progress().coins(), 0);
    g->tick(2000);
    EXPECT_EQ(service.save().revision, 0);

    service.signedOut = true;
    earn(1);
    g->tick(3);
    service.signedOut = false;
    service.account = Fake::kAccount;
    signIn();
    EXPECT_EQ(g->progress().coins(), 11);
    g->tick(2);
    EXPECT_EQ(cloudCoins(), 11);
}

TEST_F(CloudFlow, ANewAccountIsOfferedTheAnonymousSaveOnce) {
    for (const int button : {0, 1}) {
        service.saves.clear();
        std::filesystem::remove_all(dir / "accounts");
        writeSave(save);
        const std::string before = contents(save);
        start();
        answer(account::Outcome::NoSession);
        service.choose(account::Action::Type::ShowRegister);
        g->tick();
        service.press();
        g->tick();
        signIn();
        EXPECT_EQ(g->state(), State::ImportSave);
        EXPECT_TRUE(service.puts.empty());
        choose(button);
        EXPECT_EQ(g->state(), State::Hub);
        EXPECT_EQ(g->progress().coins(), button == 0 ? 42 : 0);
        g->tick(3);
        EXPECT_EQ(service.save().revision, button == 0 ? 1 : 0);
        EXPECT_EQ(contents(save), before);
        g.reset();
        service.puts.clear();
    }
}

TEST_F(CloudFlow, LoggingInNeverOffersTheAnonymousSave) {
    writeSave(save);
    signIn();
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(g->progress().coins(), 0);
}

class LogOutFlow : public CloudFlow {
  protected:
    // From the HUB or a level: pause, the last row, then the confirmation.
    void askToLogOut() {
        g->key(SDL_SCANCODE_ESCAPE);
        g->key(SDL_SCANCODE_UP); // wraps to the last row
        g->key(SDL_SCANCODE_RETURN);
        ASSERT_EQ(g->state(), State::ConfirmLogOut);
    }
    void confirmLogOut() {
        askToLogOut();
        g->key(SDL_SCANCODE_DOWN);
        g->key(SDL_SCANCODE_RETURN);
        g->tick(3);
    }
    void finishLogOut() {
        answer(account::Outcome::LoggedOut);
        g->tick();
        answer(account::Outcome::NoSession);
        ASSERT_EQ(g->state(), State::Login);
    }
    void logInAs(const char* account) {
        service.account = account;
        service.press();
        g->tick();
        signIn();
    }
    std::filesystem::path cache(const char* account) {
        return dir / "accounts" / account;
    }
};

TEST_F(LogOutFlow, CancellingChangesNothing) {
    signIn();
    askToLogOut();
    g->key(SDL_SCANCODE_RETURN); // Cancel is selected
    EXPECT_EQ(g->state(), State::Paused);
    g->key(SDL_SCANCODE_ESCAPE); // resume
    askToLogOut();
    g->key(SDL_SCANCODE_ESCAPE);
    EXPECT_EQ(g->state(), State::Paused);
    EXPECT_EQ(service.logOuts, 0);
}

TEST_F(LogOutFlow, SendsProgressThenLogsOutAndForgetsTheAccount) {
    signIn();
    g->progress().restoreCoins(12);
    g->markUnsaved();
    confirmLogOut();
    EXPECT_EQ(cloudCoins(), 12);
    EXPECT_EQ(service.logOuts, 1);
    finishLogOut();
    EXPECT_EQ(g->progress().coins(), 0);
    EXPECT_FALSE(std::filesystem::exists(cache(Fake::kAccount)));
}

TEST_F(LogOutFlow, IsNotPretendedWhenTheServerCannotBeReached) {
    signIn();
    confirmLogOut();
    answer(account::Outcome::Unreachable);
    g->tick(600);
    EXPECT_EQ(g->state(), State::LogOut);
    choose(0); // try again
    EXPECT_EQ(service.logOuts, 2);
    answer(account::Outcome::Unreachable);
    choose(1); // stay
    EXPECT_EQ(g->state(), State::Hub);
}

TEST_F(LogOutFlow, WarnsWhenProgressCannotBeSentAndKeepsItForThatAccount) {
    signIn();
    service.down = true;
    g->progress().restoreCoins(12);
    g->markUnsaved();
    confirmLogOut();
    EXPECT_EQ(g->state(), State::LogOut);
    choose(0); // stay logged in
    EXPECT_EQ(g->state(), State::Hub);
    EXPECT_EQ(service.logOuts, 0);
    confirmLogOut();
    choose(1); // log out anyway
    EXPECT_EQ(service.logOuts, 1);
    service.down = false;
    finishLogOut();
    EXPECT_TRUE(std::filesystem::exists(cache(Fake::kAccount)));

    logInAs(Fake::kOtherAccount);
    EXPECT_EQ(g->progress().coins(), 0);
    g->tick(2000);
    EXPECT_EQ(service.save().revision, 0);
    confirmLogOut();
    finishLogOut();

    logInAs(Fake::kAccount);
    EXPECT_EQ(g->progress().coins(), 12);
    g->tick(2);
    EXPECT_EQ(cloudCoins(), 12);
}

TEST_F(LogOutFlow, NothingOfOnePlayerReachesTheNext) {
    signIn();
    const float volume = g->settings().masterVolume;
    const std::vector<Binding> jump = g->input().bindings(Action::Jump);
    for (int round = 0; round < 3; ++round) {
        g->progress().restoreCoins(50);
        g->progress().addMapPiece("only_mine");
        g->settings().masterVolume = 0.1f;
        g->input().rebind(Action::Jump, Binding::key(SDL_SCANCODE_J));
        g->markUnsaved();
        confirmLogOut();
        finishLogOut();
        EXPECT_EQ(g->settings().masterVolume, volume);
        logInAs(Fake::kOtherAccount);
        EXPECT_EQ(g->progress().coins(), 0);
        EXPECT_FALSE(g->progress().ownsMapPiece("only_mine"));
        EXPECT_EQ(g->settings().masterVolume, volume);
        EXPECT_EQ(g->input().bindings(Action::Jump), jump);
        EXPECT_EQ(service.save().revision, 0);
        confirmLogOut();
        finishLogOut();
        logInAs(Fake::kAccount);
        EXPECT_EQ(g->progress().coins(), 50); // and it comes back to its owner
    }
}

TEST_F(CloudFlow, TheImportQuestionIsAskedAgainIfThePageClosedOnIt) {
    writeSave(save);
    start();
    answer(account::Outcome::NoSession);
    service.choose(account::Action::Type::ShowRegister);
    g->tick();
    service.press();
    g->tick();
    signIn();
    EXPECT_EQ(g->state(), State::ImportSave);
    g.reset();
    signIn(); // the kept session, on the next visit
    EXPECT_EQ(g->state(), State::ImportSave);
    choose(1);
    g.reset();
    signIn();
    EXPECT_EQ(g->state(), State::Hub);
}
