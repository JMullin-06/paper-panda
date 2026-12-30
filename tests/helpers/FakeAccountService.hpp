#pragma once
#include "account/AccountService.hpp"

#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace pp::test {

// Stands in for the page's form and the server: tests queue what the player does and what the
// server answers, then read what the game asked for.
class FakeAccountService final : public account::AccountService {
  public:
    std::deque<account::Action> actions;
    std::optional<account::Result> result;
    std::vector<account::Form> sent;
    account::View view;
    int checks = 0; // session checks asked for
    bool visible = false;

    bool available() const override {
        return true;
    }
    void show(const account::View& v) override {
        view = v, visible = true;
    }
    void hide() override {
        visible = false;
    }
    std::optional<account::Action> takeAction() override {
        if (actions.empty())
            return std::nullopt;
        account::Action next = actions.front();
        actions.pop_front();
        return next;
    }
    void checkSession() override {
        ++checks;
    }
    void submit(account::Form form) override {
        sent.push_back(form);
    }
    std::optional<account::Result> takeResult() override {
        return std::exchange(result, std::nullopt);
    }

    void press(std::string name = "Panda_1", int length = 12, bool matches = true) {
        actions.push_back({account::Action::Type::Submit, std::move(name), length, matches});
    }
    void choose(account::Action::Type type) {
        actions.push_back({type, "", 0, false});
    }
    void answer(account::Outcome outcome, int retryAfter = 0, std::string username = "") {
        result = account::Result{outcome, retryAfter, std::move(username)};
    }
};

} // namespace pp::test
