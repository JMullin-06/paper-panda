#include "ui/screens/AccountScreen.hpp"

#include <algorithm>
#include <cctype>

namespace pp::screens {
namespace {

constexpr int kNameMin = 3, kNameMax = 16;
constexpr int kPasswordMin = 10, kPasswordMax = 128;
constexpr SDL_Color kRed{150, 40, 36, 255};

std::string waitText(int seconds) {
    if (seconds < 1)
        seconds = 1;
    if (seconds < 90)
        return std::to_string(seconds) + (seconds == 1 ? " second" : " seconds");
    return std::to_string((seconds + 59) / 60) + " minutes";
}

// Centred lines of the 8x8 font, broken at spaces to fit `columns` characters.
void drawWrapped(Renderer& r, float centreX, float y, std::string text, std::size_t columns,
                 SDL_Color color) {
    while (!text.empty()) {
        std::size_t cut = text.size();
        if (cut > columns) {
            cut = text.rfind(' ', columns);
            if (cut == std::string::npos || cut == 0)
                cut = columns;
        }
        const std::string line = text.substr(0, cut);
        r.drawDebugText(centreX - static_cast<float>(line.size()) * 4.f, y, line, color);
        text.erase(0, cut);
        if (!text.empty() && text.front() == ' ')
            text.erase(0, 1);
        y += 11.f;
    }
}

} // namespace

std::string registrationProblem(const account::Action& a) {
    const bool nameOk = a.username.size() >= kNameMin && a.username.size() <= kNameMax &&
                        std::all_of(a.username.begin(), a.username.end(), [](unsigned char c) {
                            return c < 128 && (std::isalnum(c) || c == '_');
                        });
    if (!nameOk)
        return "Username: 3-16 letters, numbers or _";
    if (a.passwordLength < kPasswordMin)
        return "Password: at least 10 characters";
    if (a.passwordLength > kPasswordMax)
        return "Password: at most 128 characters";
    if (!a.confirmMatches)
        return "The passwords do not match";
    return "";
}

AccountScreen::AccountScreen(account::AccountService& service) : service_(service) {
    check();
}

void AccountScreen::check() {
    form_ = account::Form::Checking;
    error_.clear();
    busy_ = true;
    busyTime_ = 0.f;
    service_.checkSession();
}

bool AccountScreen::update(float dt, const SDL_FRect& area) {
    if (signedIn_)
        return true;
    if (busy_) {
        busyTime_ += dt;
        if (const auto result = service_.takeResult())
            finish(*result);
    }
    // Presses made while a request runs are taken and dropped, never queued for afterwards.
    while (const auto action = service_.takeAction()) {
        if (!busy_ && !signedIn_)
            act(*action);
    }
    if (signedIn_) {
        service_.hide();
        return true;
    }
    service_.show({form_, busy_, message(), area});
    return false;
}

void AccountScreen::act(const account::Action& action) {
    using Type = account::Action::Type;
    if (form_ == account::Form::OtherTab)
        return;
    if (form_ == account::Form::Offline) {
        if (action.type == Type::Submit)
            check(); // its only button: try again
        return;
    }
    if (action.type != Type::Submit) {
        form_ = action.type == Type::ShowRegister ? account::Form::Register : account::Form::Login;
        error_.clear();
        return;
    }
    if (form_ == account::Form::Register) {
        error_ = registrationProblem(action);
    } else {
        error_ = action.username.empty() || action.passwordLength == 0
                     ? "Enter your username and password"
                     : "";
    }
    if (!error_.empty())
        return;
    username_ = action.username;
    busy_ = true;
    busyTime_ = 0.f;
    service_.submit(form_);
}

void AccountScreen::finish(const account::Result& result) {
    using Outcome = account::Outcome;
    busy_ = false;
    if (result.outcome == Outcome::SignedIn) {
        signedIn_ = true;
        error_.clear();
        if (!result.username.empty())
            username_ = result.username;
        return;
    }
    if (form_ == account::Form::Checking) {
        finishCheck(result);
        return;
    }
    switch (result.outcome) {
    case Outcome::SignedIn: // handled above
        break;
    case Outcome::BadCredentials:
        error_ = "Wrong username or password";
        break;
    case Outcome::UsernameTaken:
        error_ = "That username is taken";
        break;
    case Outcome::TooManyAttempts:
        error_ = "Too many attempts. Try again in " + waitText(result.retryAfter);
        break;
    case Outcome::Invalid:
        error_ = "The server refused those details";
        break;
    case Outcome::Unreachable:
        error_ = "Can't reach the server. Try again";
        break;
    case Outcome::NoSession: // only a session check gets these two
    case Outcome::OtherTab:
    case Outcome::Failed:
        error_ = "Something went wrong. Try again";
        break;
    }
}

void AccountScreen::finishCheck(const account::Result& result) {
    using Outcome = account::Outcome;
    if (result.outcome == Outcome::NoSession) {
        form_ = account::Form::Login;
    } else if (result.outcome == Outcome::OtherTab) {
        form_ = account::Form::OtherTab;
    } else {
        form_ = account::Form::Offline;
        error_ = result.outcome == Outcome::Unreachable
                     ? "Can't reach the server. Check your connection"
                     : "Something went wrong on the way";
    }
}

std::string AccountScreen::message() const {
    if (form_ == account::Form::OtherTab)
        return "Paper Panda is open in another tab. Close that tab to play here";
    if (!busy_)
        return error_;
    const std::string what = form_ == account::Form::Login      ? "Logging in"
                             : form_ == account::Form::Register ? "Creating your account"
                                                                : "Checking your login";
    return what + std::string(1 + static_cast<std::size_t>(busyTime_ * 3.f) % 3, '.');
}

// The fields and buttons are the form's own (web/accounts.js), placed on the cards in the art
// (tools/make_login_art.py). The positions here match both.
void AccountScreen::render(Renderer& r, const Texture& page) const {
    r.drawImage(page, {0.f, 0.f, 640.f, 360.f});
    const SDL_Color ink{40, 30, 20, 255};
    const SDL_Color color = busy_ ? ink : kRed;
    if (form_ == account::Form::Login) {
        drawWrapped(r, 220.f, 94.f, "Log in", 28, ink);
        drawWrapped(r, 220.f, 274.f, message(), 30, color);
        drawWrapped(r, 465.f, 94.f, "New here?", 17, ink);
        drawWrapped(r, 465.f, 200.f, "Start your own adventure", 17, ink);
    } else if (form_ == account::Form::Register) {
        drawWrapped(r, 320.f, 74.f, "Create Account", 30, ink);
        drawWrapped(r, 320.f, 90.f, "There is no password recovery", 32, ink);
        drawWrapped(r, 320.f, 312.f, message(), 32, color);
    } else {
        const char* title = form_ == account::Form::Checking  ? "One moment"
                            : form_ == account::Form::Offline ? "Can't connect"
                                                              : "Already open";
        drawWrapped(r, 320.f, 130.f, title, 30, ink);
        drawWrapped(r, 320.f, 168.f, message(), 30, form_ == account::Form::Offline ? kRed : ink);
    }
}

} // namespace pp::screens
