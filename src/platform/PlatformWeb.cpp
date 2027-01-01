#include "platform/Platform.hpp"

#include "core/Game.hpp"

#include <emscripten.h>
#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <optional>
#include <string>

namespace pp::platform {
namespace {

// web/pre.js loads the saves before main() and does the syncing.
EM_JS(int, savesReadable, (), { return Module['ppSaves'].readable ? 1 : 0; });
EM_JS(void, commitSaves, (), { Module['ppSaves'].commit(); });
EM_JS(int, takeSaveFailure, (), { return Module['ppSaves'].takeFailure() ? 1 : 0; });

class BrowserStorage : public SaveStorage {
  public:
    bool readable() const override { return savesReadable() != 0; }
    void commit() override { commitSaves(); }
    bool takeFailure() override { return takeSaveFailure() != 0; }
};

// web/shell.js draws the page around the game. A custom page without it still runs.
EM_JS(int, pageIsFullscreen, (), {
    return Module['ppShell'] && Module['ppShell'].isFullscreen() ? 1 : 0;
});
EM_JS(void, pageSetFullscreen, (int on), {
    if (Module['ppShell']) Module['ppShell'].setFullscreen(!!on);
});
EM_JS(void, pageShowFatal, (const char* what), {
    if (Module['ppShell']) Module['ppShell'].fatal(UTF8ToString(what));
});

class BrowserScreen : public PageScreen {
  public:
    bool fullscreen() const override { return pageIsFullscreen() != 0; }
    void setFullscreen(bool on) override { pageSetFullscreen(on ? 1 : 0); }
};

// Closing a tab ends the program without warning. Being hidden is the last reliable notice.
EM_JS(void, installSaveFlush, (), {
    document.addEventListener('visibilitychange', function() {
        if (document.visibilityState === 'hidden') _ppFlushSaves();
    });
    window.addEventListener('pagehide', function() { _ppFlushSaves(); });
});

#ifdef PP_ACCOUNTS
// web/accounts.js owns the form, so passwords never enter the game's memory.
EM_JS(void, accountShow, (int form, int busy, const char* message, float x, float y, float w), {
    Module['ppAccounts'].show(form, !!busy, UTF8ToString(message), x, y, w);
});
EM_JS(void, accountHide, (), { Module['ppAccounts'].hide(); });
EM_JS(void, accountCheckSession, (), { Module['ppAccounts'].checkSession(); });
EM_JS(void, accountSubmit, (int form), { Module['ppAccounts'].submit(form); });
EM_JS(char*, accountTakeAction, (), { return stringToNewUTF8(Module['ppAccounts'].takeAction()); });
EM_JS(char*, accountTakeResult, (), { return stringToNewUTF8(Module['ppAccounts'].takeResult()); });
EM_JS(void, accountLogOut, (), { Module['ppAccounts'].logOut(); });
EM_JS(void, accountFetchSave, (int request), { Module['ppAccounts'].fetchSave(request); });
EM_JS(void, accountPutSave, (int request, double base, const char* id, int replace, const char* data, int keepalive), {
    Module['ppAccounts'].putSave(request, base, UTF8ToString(id), !!replace, UTF8ToString(data), !!keepalive);
});
EM_JS(char*, accountTakeCloudResult, (), { return stringToNewUTF8(Module['ppAccounts'].takeCloudResult()); });
EM_JS_DEPS(accounts, "$stringToNewUTF8");

// Null for "nothing". The string was allocated by the call that returned it.
std::optional<nlohmann::json> takeJson(char* text) {
    const std::unique_ptr<char, decltype(&std::free)> owned(text, &std::free);
    if (!owned || !*owned) return std::nullopt;
    return nlohmann::json::parse(owned.get());
}

class BrowserAccounts : public account::AccountService {
  public:
    bool available() const override { return true; }
    void show(const account::View& v) override {
        accountShow(static_cast<int>(v.form), v.busy ? 1 : 0, v.message.c_str(), v.area.x, v.area.y, v.area.w);
    }
    void hide() override { accountHide(); }
    std::optional<account::Action> takeAction() override {
        const auto data = takeJson(accountTakeAction());
        if (!data) return std::nullopt;
        using Type = account::Action::Type;
        const std::string type = data->at("type");
        return account::Action{type == "register" ? Type::ShowRegister
                               : type == "login"  ? Type::ShowLogin
                                                  : Type::Submit,
                               data->at("username"), data->at("passwordLength"), data->at("confirmMatches")};
    }
    void checkSession() override { accountCheckSession(); }
    void submit(account::Form form) override { accountSubmit(static_cast<int>(form)); }
    std::optional<account::Result> takeResult() override {
        const auto data = takeJson(accountTakeResult());
        if (!data) return std::nullopt;
        using Outcome = account::Outcome;
        const std::string name = data->at("outcome");
        const Outcome outcome = name == "signedIn"          ? Outcome::SignedIn
                                : name == "badCredentials"  ? Outcome::BadCredentials
                                : name == "usernameTaken"   ? Outcome::UsernameTaken
                                : name == "tooManyAttempts" ? Outcome::TooManyAttempts
                                : name == "invalid"         ? Outcome::Invalid
                                : name == "noSession"       ? Outcome::NoSession
                                : name == "otherTab"        ? Outcome::OtherTab
                                : name == "unreachable"     ? Outcome::Unreachable
                                : name == "loggedOut"       ? Outcome::LoggedOut
                                                            : Outcome::Failed;
        return account::Result{outcome, data->at("retryAfter"), data->at("username"), data->at("accountId")};
    }
    void logOut() override { accountLogOut(); }
    void fetchSave(int request) override { accountFetchSave(request); }
    void putSave(const account::Upload& u) override {
        accountPutSave(u.request, static_cast<double>(u.baseRevision), u.mutationId.c_str(), u.replace ? 1 : 0,
                       u.data.c_str(), u.keepalive ? 1 : 0);
    }
    std::optional<account::CloudResult> takeCloudResult() override {
        const auto data = takeJson(accountTakeCloudResult());
        if (!data) return std::nullopt;
        using Outcome = account::CloudOutcome;
        const std::string name = data->at("outcome");
        const Outcome outcome = name == "ok"            ? Outcome::Ok
                                : name == "conflict"    ? Outcome::Conflict
                                : name == "signedOut"   ? Outcome::SignedOut
                                : name == "rejected"    ? Outcome::Rejected
                                : name == "unreachable" ? Outcome::Unreachable
                                                        : Outcome::Failed;
        return account::CloudResult{data->at("request"), outcome, data->at("revision"), data->at("data")};
    }
};
#endif

// Outlives main(), which returns as soon as the frame callback is registered.
std::unique_ptr<Game> game;

// stderr is the browser console's error stream. The page tells the player too.
void fail(const char* what) {
    std::fprintf(stderr, "Fatal: %s\n", what);
    pageShowFatal(what);
}

// Browsers keep audio suspended until the player presses or clicks something, and some only
// let it resume from inside that event. SDL resumes from a timer, so also do it here. The
// listeners stay: audio can be suspended again later (a phone call, a sleeping computer).
// Module.SDL3.audioContext is SDL's own; check it still exists when updating SDL.
EM_JS(void, installAudioUnlock, (), {
    var unlock = function() {
        var context = Module['SDL3'] && Module['SDL3'].audioContext;
        if (context && context.state !== 'running' && context.state !== 'closed') {
            context.resume().catch(function() {}); // refused: the next press tries again
        }
    };
    // Capture phase, so nothing on the page can swallow the event first.
    ['keydown', 'pointerdown', 'pointerup', 'touchend'].forEach(function(type) {
        window.addEventListener(type, unlock, true);
    });
});

// Creating a context and closing it again is the only reliable way to know it will not throw.
EM_JS(int, canCreateAudioContext, (), {
    try {
        var context = new (window.AudioContext || window.webkitAudioContext)();
        context.close();
        return 1;
    } catch (error) {
        return 0;
    }
});

// One requestAnimationFrame callback.
void frame() {
    try {
        if (game->tick()) return;
        game->shutdown();
    } catch (const std::exception& e) {
        fail(e.what());
    }
    emscripten_cancel_main_loop();
    game.reset();
}

} // namespace

// Called from the page. No frames run in a hidden tab, so this can't wait for the next one.
extern "C" EMSCRIPTEN_KEEPALIVE void ppFlushSaves() {
    if (!game) return;
    try {
        game->flush();
    } catch (const std::exception& e) {
        fail(e.what());
    }
}

Rules rules() { return browserRules(); }

bool canQuit() { return false; }

bool audioUsable() { return canCreateAudioContext() != 0; }

SaveStorage& saveStorage() {
    static BrowserStorage storage;
    return storage;
}

PageScreen& pageScreen() {
    static BrowserScreen screen;
    return screen;
}

account::AccountService& accountService() {
#ifdef PP_ACCOUNTS
    static BrowserAccounts service;
#else
    static account::UnavailableAccountService service;
#endif
    return service;
}

int runGame() {
#ifdef PP_ACCOUNTS
    // Otherwise SDL takes every key pressed on the page, including those typed into the form.
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif
    try {
        game = std::make_unique<Game>();
    } catch (const std::exception& e) {
        fail(e.what());
        return 1;
    }
    installAudioUnlock();
    installSaveFlush();
    // 0 fps: follow the display. false: return normally instead of unwinding the stack.
    emscripten_set_main_loop(frame, 0, false);
    return 0;
}

} // namespace pp::platform
