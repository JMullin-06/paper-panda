#pragma once
#include "account/AccountService.hpp"
#include "save/SaveFile.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

// Keeps one account's save in step with the server. The game plays from a local copy, so it never
// waits for the network after loading; this decides what to send, when, and what to do when the
// server has something else. Rules: docs/accounts/ARCHITECTURE.md §8.
namespace pp::account {

class CloudSync {
  public:
    enum class Phase {
        Idle,
        Loading,
        LoadFailed, // retryLoad()
        Conflict,   // keepCloud() or keepDevice()
        Ready,
        SignedOut // begin() again once the player has logged in
    };
    static constexpr float kInterval = 15.f; // seconds between routine uploads
    static constexpr float kFirstRetry = 2.f, kLastRetry = 60.f;

    // `root` holds one folder per account. `hasProgress` says whether a save is more than a new game.
    CloudSync(AccountService& service, std::filesystem::path root, SaveStorage* storage,
              std::function<bool(const ProgressState&)> hasProgress);

    // False if `accountId` is not a UUID, which must not become part of a path.
    bool begin(const std::string& accountId);
    void retryLoad();
    void update(float dt);
    Phase phase() const {
        return phase_;
    }
    // A save the game must now show: once after loading, and after a conflict goes the cloud's way.
    std::optional<SaveData> takeData();
    // Where the game writes this account's save.
    std::filesystem::path cachePath() const {
        return folder_ / "save.json";
    }
    // The server has no save for this account yet.
    bool cloudEmpty() const {
        return revision_ == 0;
    }

    void changed(const SaveData& data); // after the game has written it to cachePath()
    void newGame();                     // the next upload deliberately replaces progress
    void hidden();                      // the page may not come back: send now
    void keepCloud();
    void keepDevice();

    void flush();  // send what is left now, ignoring the gap between uploads
    bool stuck() const { // flush() can't finish without the player or the network
        return offline_ || rejected_ || phase_ != Phase::Ready;
    }
    void forget(); // delete this account's copy from the browser
    bool offline() const {
        return offline_;
    }
    bool takeRejected(); // true once after the server refuses a save
    bool allSent() const {
        return !pending_;
    }

  private:
    struct Sent {
        std::string mutationId;
        std::string data;
        bool replace = false;
    };
    enum class Waiting { Nothing, Fetch, Put };

    void fetch();
    void put(bool keepalive);
    void receive(const CloudResult& result);
    void reconcile(const CloudResult& result);
    void backOff();
    void readState();
    void writeState() const;
    bool progressIn(const std::string& text) const;

    AccountService& service_;
    std::filesystem::path root_, folder_;
    SaveStorage* storage_;
    std::function<bool(const ProgressState&)> hasProgress_;

    Phase phase_ = Phase::Idle;
    Waiting waiting_ = Waiting::Nothing;
    int request_ = 0; // never reset, so a late answer to an earlier login is ignored
    bool loading_ = false;
    bool stale_ = false; // refused as out of date: fetch before sending again

    // Kept in sync.json
    long long base_ = 0; // the cloud revision the local save grew from
    bool pending_ = false;
    bool replace_ = false;
    std::optional<Sent> sent_; // sent and not yet answered for

    std::string local_, synced_; // the save as last written, and as the server last had it
    std::string cloud_;          // during a conflict
    long long revision_ = 0;
    bool cloudProgress_ = false;
    std::string milestones_;
    bool urgent_ = false;
    bool flushing_ = false;
    bool offline_ = false;
    bool rejected_ = false;
    float sinceSend_ = kInterval;
    float wait_ = 0.f, delay_ = 0.f;
    std::optional<SaveData> data_;
};

} // namespace pp::account
