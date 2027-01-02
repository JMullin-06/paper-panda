#pragma once
#include "account/AccountService.hpp"
#include "render/Renderer.hpp"

#include <string>

namespace pp::screens {

// Everything before the game: the session check, then the login and create-account screens if
// it finds nobody. Holds the rules, the messages and the one request in flight.
class AccountScreen {
  public:
    // Starts the session check.
    // `notice` is shown if the check finds nobody logged in.
    explicit AccountScreen(account::AccountService& service, std::string notice = "");

    // One fixed step. True once the player is signed in; the form is then gone.
    bool update(float dt, const SDL_FRect& area);

    account::Form form() const {
        return form_;
    }
    bool busy() const {
        return busy_;
    }
    const std::string& accountId() const {
        return accountId_;
    }
    // The sign-in was by creating the account.
    bool created() const {
        return signedIn_ && form_ == account::Form::Register;
    }
    const std::string& username() const {
        return username_;
    }
    // What is shown under the form, "" for nothing.
    std::string message() const;

    // The page art for the current form, and the text on it.
    void render(Renderer& r, const Texture& page) const;

  private:
    void act(const account::Action& action);
    void finish(const account::Result& result);
    void finishCheck(const account::Result& result);
    void check();

    account::AccountService& service_;
    std::string accountId_;
    std::string notice_;
    account::Form form_ = account::Form::Checking;
    bool busy_ = false;
    bool signedIn_ = false;
    float busyTime_ = 0.f;
    std::string error_;
    std::string username_;
};

// "" when a new account may have these; otherwise what to tell the player. The server applies
// the same rules (backend/src/credentials.ts).
std::string registrationProblem(const account::Action& action);

} // namespace pp::screens
