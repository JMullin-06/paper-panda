#pragma once
#include <SDL3/SDL_rect.h>
#include <optional>
#include <string>

// What the game needs from whatever holds the account: a form the player types into and a server
// that answers. Passwords are typed, checked for length and sent without ever reaching the game.
namespace pp::account {

// Checking: asking whether this browser is still logged in. Offline: that could not be asked.
// OtherTab: the game is already open in another tab, which has the save.
// web/accounts.js counts on this order.
enum class Form { Login, Register, Checking, Offline, OtherTab };

// Something the player did on the form.
struct Action {
    enum class Type { Submit, ShowRegister, ShowLogin };
    Type type = Type::Submit;
    std::string username;
    int passwordLength = 0;      // in characters
    bool confirmMatches = false; // Register only
};

enum class Outcome {
    SignedIn,
    BadCredentials,
    UsernameTaken,
    TooManyAttempts,
    Invalid,
    NoSession, // nobody is logged in here, or the login has run out
    OtherTab,
    Unreachable,
    Failed,
    LoggedOut // answering logOut()
};

struct Result {
    Outcome outcome = Outcome::Failed;
    int retryAfter = 0;   // seconds, with TooManyAttempts
    std::string username;  // with SignedIn, as the server has it
    std::string accountId; // with SignedIn
};

// One write of the account's save (docs/accounts/API.md).
struct Upload {
    int request = 0; // echoed in the answer
    long long baseRevision = 0;
    std::string mutationId;
    bool replace = false;
    std::string data;       // the save document
    bool keepalive = false; // the page is going away
};

enum class CloudOutcome {
    Ok,
    Conflict,  // somebody else has written since baseRevision
    SignedOut, // the login has ended, or now belongs to another
    Rejected,  // the server will never take this save
    Unreachable,
    Failed
};

struct CloudResult {
    int request = 0;
    CloudOutcome outcome = CloudOutcome::Failed;
    long long revision = 0;
    std::string data{}; // answering fetchSave; empty for an account with no save
};

// How the form should look now.
struct View {
    Form form = Form::Login;
    bool busy = false;          // a request is running
    std::string message;        // also read out by screen readers
    SDL_FRect area{0, 0, 1, 1}; // where the 640x360 picture is, as fractions of the window
};

class AccountService {
  public:
    virtual ~AccountService() = default;
    // False: this build has no accounts and the game starts at once.
    virtual bool available() const = 0;
    virtual void show(const View& view) = 0; // every update while a form is up
    virtual void hide() = 0;                 // removes the form and what was typed
    virtual std::optional<Action> takeAction() = 0;
    virtual void checkSession() = 0;    // is this browser still logged in?
    virtual void submit(Form form) = 0; // send what is typed
    virtual std::optional<Result> takeResult() = 0;
    virtual void logOut() = 0; // answered through takeResult()
    virtual void fetchSave(int request) = 0;
    virtual void putSave(const Upload& upload) = 0;
    virtual std::optional<CloudResult> takeCloudResult() = 0;
};

class UnavailableAccountService final : public AccountService {
  public:
    bool available() const override {
        return false;
    }
    void show(const View&) override {}
    void hide() override {}
    std::optional<Action> takeAction() override {
        return std::nullopt;
    }
    void checkSession() override {}
    void submit(Form) override {}
    std::optional<Result> takeResult() override {
        return std::nullopt;
    }
    void logOut() override {}
    void fetchSave(int) override {}
    void putSave(const Upload&) override {}
    std::optional<CloudResult> takeCloudResult() override {
        return std::nullopt;
    }
};

} // namespace pp::account
