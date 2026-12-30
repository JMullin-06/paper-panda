// Unit: the login and create-account rules, without a window.
#include "ui/screens/AccountScreen.hpp"

#include "FakeAccountService.hpp"

#include <gtest/gtest.h>

using namespace pp;
using FormAction = account::Action;
using account::Form;
using account::Outcome;

class AccountForm : public ::testing::Test {
  protected:
    test::FakeAccountService service;
    screens::AccountScreen screen{service};

    bool step(float dt = 1.f / 60.f) {
        return screen.update(dt, {0.f, 0.f, 1.f, 1.f});
    }
    void openRegister() {
        service.choose(FormAction::Type::ShowRegister);
        step();
    }
};

// The forms: the session check has found nobody logged in.
class AccountScreenTest : public AccountForm {
  protected:
    void SetUp() override {
        service.answer(Outcome::NoSession);
        step();
    }
};

TEST_F(AccountScreenTest, StartsOnAnEmptyLoginForm) {
    EXPECT_FALSE(step());
    EXPECT_TRUE(service.visible);
    EXPECT_EQ(service.view.form, Form::Login);
    EXPECT_FALSE(service.view.busy);
    EXPECT_EQ(service.view.message, "");
}

TEST_F(AccountScreenTest, SwitchesFormsAndDropsTheOldError) {
    service.press("", 0);
    step();
    ASSERT_NE(screen.message(), "");
    openRegister();
    EXPECT_EQ(service.view.form, Form::Register);
    EXPECT_EQ(screen.message(), "");
    service.choose(FormAction::Type::ShowLogin);
    step();
    EXPECT_EQ(service.view.form, Form::Login);
}

TEST_F(AccountScreenTest, EmptyLoginFieldsSendNothing) {
    for (const auto& [name, length] : {std::pair{"", 12}, std::pair{"Panda", 0}}) {
        service.press(name, length);
        step();
        EXPECT_EQ(screen.message(), "Enter your username and password");
    }
    EXPECT_TRUE(service.sent.empty());
}

TEST_F(AccountScreenTest, RefusesNewAccountsThatBreakTheRules) {
    openRegister();
    const FormAction bad[] = {{FormAction::Type::Submit, "ab", 12, true},
                              {FormAction::Type::Submit, "seventeen_letters", 12, true},
                              {FormAction::Type::Submit, "no spaces", 12, true},
                              {FormAction::Type::Submit, "Panda", 9, true},
                              {FormAction::Type::Submit, "Panda", 129, true},
                              {FormAction::Type::Submit, "Panda", 12, false}};
    for (const FormAction& action : bad) {
        service.actions.push_back(action);
        step();
        EXPECT_NE(screen.message(), "") << action.username << " " << action.passwordLength;
    }
    EXPECT_TRUE(service.sent.empty());
    for (const FormAction& action :
         {FormAction{FormAction::Type::Submit, "abc", 10, true},
          FormAction{FormAction::Type::Submit, "Sixteen_letters1", 128, true}}) {
        EXPECT_EQ(screens::registrationProblem(action), "");
    }
}

TEST_F(AccountScreenTest, SendsOnceAndIgnoresPressesWhileBusy) {
    service.press();
    service.press();
    service.choose(FormAction::Type::ShowRegister);
    step();
    service.press();
    step();
    EXPECT_EQ(service.sent.size(), 1u);
    EXPECT_TRUE(service.view.busy);
    EXPECT_EQ(service.view.form, Form::Login);
    EXPECT_EQ(service.view.message.rfind("Logging in", 0), 0u);
    // Nothing dropped above comes back once the answer arrives.
    service.answer(Outcome::Unreachable);
    step();
    EXPECT_FALSE(service.view.busy);
    EXPECT_EQ(service.sent.size(), 1u);
    service.press();
    step();
    EXPECT_EQ(service.sent.size(), 2u);
}

TEST_F(AccountScreenTest, ExplainsEveryRefusal) {
    const std::pair<Outcome, const char*> cases[] = {
        {Outcome::BadCredentials, "Wrong username or password"},
        {Outcome::UsernameTaken, "That username is taken"},
        {Outcome::Invalid, "The server refused those details"},
        {Outcome::Unreachable, "Can't reach the server. Try again"},
        {Outcome::Failed, "Something went wrong. Try again"}};
    for (const auto& [outcome, text] : cases) {
        service.press();
        step();
        service.answer(outcome);
        EXPECT_FALSE(step());
        EXPECT_EQ(service.view.message, text);
    }
}

TEST_F(AccountScreenTest, SaysHowLongToWait) {
    const std::pair<int, const char*> cases[] = {
        {1, "1 second"}, {89, "89 seconds"}, {900, "15 minutes"}};
    for (const auto& [seconds, text] : cases) {
        service.press();
        step();
        service.answer(Outcome::TooManyAttempts, seconds);
        step();
        EXPECT_EQ(screen.message(), std::string("Too many attempts. Try again in ") + text);
    }
}

TEST_F(AccountScreenTest, SigningInRemovesTheForm) {
    service.press("Panda_1");
    step();
    service.answer(Outcome::SignedIn);
    EXPECT_TRUE(step());
    EXPECT_FALSE(service.visible);
    EXPECT_EQ(screen.username(), "Panda_1");
}

class SessionCheckTest : public AccountForm {};

TEST_F(SessionCheckTest, AsksOnceAndShowsNoFieldsUntilAnswered) {
    service.press(); // nothing to press yet
    for (int i = 0; i < 120; ++i)
        EXPECT_FALSE(step());
    EXPECT_EQ(service.checks, 1);
    EXPECT_TRUE(service.sent.empty());
    EXPECT_EQ(service.view.form, Form::Checking);
    EXPECT_TRUE(service.view.busy);
    EXPECT_EQ(service.view.message.rfind("Checking your login", 0), 0u);
}

TEST_F(SessionCheckTest, AKeptSessionSkipsTheForms) {
    service.answer(Outcome::SignedIn, 0, "Panda_1");
    EXPECT_TRUE(step());
    EXPECT_FALSE(service.visible);
    EXPECT_EQ(screen.username(), "Panda_1");
}

TEST_F(SessionCheckTest, NoSessionOpensAnEmptyLoginForm) {
    service.answer(Outcome::NoSession);
    EXPECT_FALSE(step());
    EXPECT_EQ(service.view.form, Form::Login);
    EXPECT_EQ(service.view.message, "");
    EXPECT_FALSE(service.view.busy);
}

TEST_F(SessionCheckTest, AFailedCheckWaitsForTryAgain) {
    const std::pair<Outcome, const char*> cases[] = {
        {Outcome::Unreachable, "Can't reach the server. Check your connection"},
        {Outcome::Failed, "Something went wrong on the way"},
        {Outcome::TooManyAttempts, "Something went wrong on the way"}};
    int checks = 1;
    for (const auto& [outcome, text] : cases) {
        service.answer(outcome);
        step();
        EXPECT_EQ(service.view.form, Form::Offline);
        EXPECT_EQ(service.view.message, text);
        step(60.f);
        EXPECT_EQ(service.checks, checks); // never by itself
        service.press();
        service.press(); // a second press while checking is dropped
        step();
        EXPECT_EQ(service.checks, ++checks);
        EXPECT_EQ(service.view.form, Form::Checking);
    }
    EXPECT_TRUE(service.sent.empty());
}

TEST_F(SessionCheckTest, AnotherTabLeavesNothingToPress) {
    service.answer(Outcome::OtherTab);
    step();
    service.press();
    service.choose(FormAction::Type::ShowRegister);
    EXPECT_FALSE(step());
    EXPECT_EQ(service.view.form, Form::OtherTab);
    EXPECT_NE(service.view.message.find("another tab"), std::string::npos);
    EXPECT_EQ(service.checks, 1);
    EXPECT_TRUE(service.sent.empty());
}
