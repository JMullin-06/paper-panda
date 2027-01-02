#pragma once
#include "account/AccountService.hpp"

#include <deque>
#include <map>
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

    // The server's saves, with the real one's rules for revisions and repeated writes.
    struct Save {
        long long revision = 0;
        std::string data{}, lastMutation{}, preserved{};
    };
    static constexpr const char* kAccount = "11111111-1111-4111-8111-111111111111";
    static constexpr const char* kOtherAccount = "22222222-2222-4222-8222-222222222222";
    std::map<std::string, Save> saves;
    std::string account = kAccount;
    std::vector<account::Upload> puts;
    std::deque<account::CloudResult> cloudResults, held;
    int fetches = 0;
    bool down = false;       // nothing gets through
    bool loseAnswer = false; // the next write is applied but the answer is lost
    bool signedOut = false;
    bool hold = false; // answers wait for release()

    Save& save() {
        return saves[account];
    }
    // Another device writes.
    void elsewhere(std::string data) {
        save().data = std::move(data);
        ++save().revision;
        save().lastMutation = "elsewhere";
    }
    void release() {
        hold = false;
        for (auto& r : held)
            cloudResults.push_back(r);
        held.clear();
    }
    int logOuts = 0; // answered with answer(), like a sign-in
    void logOut() override {
        ++logOuts;
    }
    void fetchSave(int request) override {
        ++fetches;
        using Outcome = account::CloudOutcome;
        if (down)
            reply({request, Outcome::Unreachable});
        else if (signedOut)
            reply({request, Outcome::SignedOut});
        else
            reply({request, Outcome::Ok, save().revision, save().data});
    }
    void putSave(const account::Upload& u) override {
        puts.push_back(u);
        using Outcome = account::CloudOutcome;
        if (down)
            return reply({u.request, Outcome::Unreachable});
        if (signedOut)
            return reply({u.request, Outcome::SignedOut});
        Save& s = save();
        if (u.mutationId != s.lastMutation) {
            if (u.baseRevision != s.revision)
                return reply({u.request, Outcome::Conflict});
            if (u.replace)
                s.preserved = s.data;
            s.data = u.data;
            s.lastMutation = u.mutationId;
            ++s.revision;
        }
        if (std::exchange(loseAnswer, false))
            return reply({u.request, Outcome::Unreachable});
        reply({u.request, Outcome::Ok, s.revision});
    }
    std::optional<account::CloudResult> takeCloudResult() override {
        if (cloudResults.empty())
            return std::nullopt;
        account::CloudResult next = cloudResults.front();
        cloudResults.pop_front();
        return next;
    }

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
        result = account::Result{outcome, retryAfter, std::move(username), account};
    }

  private:
    void reply(account::CloudResult r) {
        (hold ? held : cloudResults).push_back(std::move(r));
    }
};

} // namespace pp::test
