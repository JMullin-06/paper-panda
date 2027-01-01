#include "account/CloudSync.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>

namespace pp::account {
namespace {

using json = nlohmann::json;

bool isUuid(const std::string& id) {
    if (id.size() != 36)
        return false;
    for (std::size_t i = 0; i < id.size(); ++i) {
        const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
        if (dash ? id[i] != '-' : !std::isxdigit(static_cast<unsigned char>(id[i])))
            return false;
    }
    return true;
}

std::string newUuid() {
    std::random_device random; // the browser's cryptographic source in the web build
    std::uniform_int_distribution<int> digit(0, 15);
    std::string id = "xxxxxxxx-xxxx-4xxx-8xxx-xxxxxxxxxxxx";
    for (char& c : id) {
        if (c == 'x')
            c = "0123456789abcdef"[digit(random)];
    }
    return id;
}

// What should reach the server without waiting: finishing, unlocking, finding and buying.
std::string milestonesOf(const ProgressState& p) {
    int complete = 0, bosses = 0, upgrades = 0;
    for (const auto& [key, record] : p.records()) {
        complete += record.complete;
        bosses += record.bossDefeated;
    }
    for (const auto& [id, level] : p.upgrades())
        upgrades += level;
    const Abilities& a = p.abilities();
    std::string out;
    for (const std::size_t n : {static_cast<std::size_t>(complete), static_cast<std::size_t>(bosses),
                                static_cast<std::size_t>(upgrades), p.mapPieces().size(), p.cosmetics().size(),
                                static_cast<std::size_t>(p.relicsSpent()),
                                static_cast<std::size_t>(a.sword + 2 * a.doubleJump + 4 * a.boomerang)})
        out += std::to_string(n) + ',';
    return out;
}

} // namespace

CloudSync::CloudSync(AccountService& service, std::filesystem::path root, SaveStorage* storage,
                     std::function<bool(const ProgressState&)> hasProgress)
    : service_(service), root_(std::move(root)), storage_(storage), hasProgress_(std::move(hasProgress)) {}

bool CloudSync::begin(const std::string& accountId) {
    if (!isUuid(accountId))
        return false;
    folder_ = root_ / accountId;
    flushing_ = false;
    base_ = revision_ = 0;
    pending_ = replace_ = stale_ = urgent_ = offline_ = rejected_ = cloudProgress_ = false;
    sent_.reset();
    data_.reset();
    local_.clear();
    synced_.clear();
    cloud_.clear();
    milestones_.clear();
    sinceSend_ = kInterval;
    wait_ = delay_ = 0.f;
    readState();
    loading_ = true;
    phase_ = Phase::Loading;
    fetch();
    return true;
}

void CloudSync::retryLoad() {
    if (phase_ != Phase::LoadFailed)
        return;
    phase_ = Phase::Loading;
    fetch();
}

std::optional<SaveData> CloudSync::takeData() {
    std::optional<SaveData> out = std::move(data_);
    data_.reset();
    return out;
}

bool CloudSync::takeRejected() {
    const bool out = rejected_;
    rejected_ = false;
    return out;
}

void CloudSync::fetch() {
    waiting_ = Waiting::Fetch;
    service_.fetchSave(++request_);
}

void CloudSync::put(bool keepalive) {
    if (!sent_) { // otherwise the same write again, which the server applies only once
        // An empty game never takes the place of progress unless the player started it.
        if (!replace_ && cloudProgress_ && !progressIn(local_)) {
            pending_ = false;
            writeState();
            return;
        }
        sent_ = Sent{newUuid(), local_, replace_};
        writeState();
    }
    urgent_ = false;
    sinceSend_ = 0.f;
    waiting_ = Waiting::Put;
    service_.putSave({++request_, base_, sent_->mutationId, sent_->replace, sent_->data, keepalive});
}

void CloudSync::update(float dt) {
    while (const std::optional<CloudResult> result = service_.takeCloudResult()) {
        if (result->request == request_ && waiting_ != Waiting::Nothing)
            receive(*result);
    }
    sinceSend_ += dt;
    wait_ = std::max(0.f, wait_ - dt);
    if (phase_ != Phase::Ready || waiting_ != Waiting::Nothing || wait_ > 0.f)
        return;
    if (stale_)
        fetch();
    else if (pending_ && (sent_ || urgent_ || flushing_ || sinceSend_ >= kInterval))
        put(false);
}

void CloudSync::flush() {
    flushing_ = true;
    offline_ = rejected_ = false; // so that a new failure can be seen
    wait_ = delay_ = 0.f;
}

void CloudSync::forget() {
    if (folder_.empty())
        return;
    std::error_code ec;
    std::filesystem::remove_all(folder_, ec);
    if (storage_ && storage_->readable())
        storage_->commit();
    folder_.clear();
    waiting_ = Waiting::Nothing;
    phase_ = Phase::Idle;
}

void CloudSync::hidden() {
    if (phase_ == Phase::Ready && waiting_ == Waiting::Nothing && !stale_ && pending_)
        put(true);
}

void CloudSync::backOff() {
    delay_ = delay_ > 0.f ? std::min(kLastRetry, delay_ * 2.f) : kFirstRetry;
    wait_ = delay_;
}

void CloudSync::receive(const CloudResult& result) {
    const Waiting was = waiting_;
    waiting_ = Waiting::Nothing;
    switch (result.outcome) {
    case CloudOutcome::SignedOut:
        phase_ = Phase::SignedOut;
        return;
    case CloudOutcome::Ok:
        break;
    case CloudOutcome::Conflict:
        stale_ = true;
        return;
    case CloudOutcome::Rejected:
        if (loading_) {
            phase_ = Phase::LoadFailed;
            return;
        }
        sent_.reset(); // sending it again would be refused again; a newer save may not be
        rejected_ = true;
        wait_ = kLastRetry;
        writeState();
        return;
    case CloudOutcome::Unreachable:
    case CloudOutcome::Failed:
        if (loading_) {
            phase_ = Phase::LoadFailed;
        } else {
            offline_ = true;
            backOff();
        }
        return;
    }
    offline_ = false;
    delay_ = 0.f;
    if (was == Waiting::Fetch) {
        reconcile(result);
        return;
    }
    base_ = revision_ = result.revision;
    synced_ = sent_->data;
    cloudProgress_ = progressIn(synced_);
    if (sent_->replace)
        replace_ = false;
    sent_.reset();
    pending_ = local_ != synced_;
    writeState();
}

void CloudSync::reconcile(const CloudResult& result) {
    std::optional<SaveData> cloud;
    std::string cloudText;
    if (result.revision > 0) {
        cloud = SaveFile::parse(result.data);
        if (!cloud) { // e.g. written by a newer game: never overwrite what can't be read
            phase_ = Phase::LoadFailed;
            stale_ = true;
            return;
        }
        cloudText = SaveFile::serialize(*cloud);
    }
    stale_ = false;
    revision_ = result.revision;
    cloudProgress_ = cloud && progressIn(cloudText);

    // Did the unanswered write get there after all?
    if (sent_ && sent_->data == cloudText) {
        base_ = revision_;
        if (sent_->replace)
            replace_ = false;
    }
    sent_.reset();

    std::optional<SaveData> cache;
    if (pending_) {
        const SaveFile::LoadResult loaded = SaveFile{cachePath(), storage_}.load();
        if (loaded.status == SaveFile::LoadStatus::Loaded || loaded.status == SaveFile::LoadStatus::Recovered)
            cache = loaded.data;
        local_ = cache ? SaveFile::serialize(*cache) : std::string{};
        if (!cache || local_ == cloudText || (!replace_ && cloudProgress_ && !progressIn(local_)))
            pending_ = false;
    }

    if (pending_ && base_ != revision_) {
        cloud_ = cloudText;
        synced_ = cloudText;
        phase_ = Phase::Conflict;
        writeState();
        return;
    }
    if (pending_) { // only this device has moved on
        synced_ = cloudText;
        urgent_ = true;
        if (loading_) {
            milestones_ = milestonesOf(cache->progress);
            data_ = std::move(cache);
        }
    } else {
        const bool differs = loading_ || local_ != cloudText;
        base_ = revision_;
        replace_ = false;
        local_ = synced_ = cloudText;
        if (differs) {
            const SaveData data = cloud ? *cloud : SaveData{};
            try {
                SaveFile{cachePath(), storage_}.save(data);
            } catch (const std::exception& e) { // the game still has it in memory
                std::fprintf(stderr, "Could not cache the save: %s\n", e.what());
            }
            milestones_ = milestonesOf(data.progress);
            data_ = data;
        }
    }
    loading_ = false;
    phase_ = Phase::Ready;
    writeState();
}

void CloudSync::keepCloud() {
    if (phase_ != Phase::Conflict)
        return;
    const SaveData data = SaveFile::parse(cloud_).value_or(SaveData{});
    base_ = revision_;
    pending_ = replace_ = false;
    local_ = synced_ = cloud_;
    try {
        SaveFile{cachePath(), storage_}.save(data);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Could not cache the save: %s\n", e.what());
    }
    milestones_ = milestonesOf(data.progress);
    data_ = data;
    loading_ = false;
    phase_ = Phase::Ready;
    writeState();
}

void CloudSync::keepDevice() {
    if (phase_ != Phase::Conflict)
        return;
    base_ = revision_;
    pending_ = replace_ = urgent_ = true; // replace: the server keeps a copy of what it had
    if (loading_) {
        if (std::optional<SaveData> data = SaveFile::parse(local_)) {
            milestones_ = milestonesOf(data->progress);
            data_ = std::move(data);
        }
    }
    loading_ = false;
    phase_ = Phase::Ready;
    writeState();
}

void CloudSync::changed(const SaveData& data) {
    if (folder_.empty() || loading_)
        return;
    local_ = SaveFile::serialize(data);
    const std::string milestones = milestonesOf(data.progress);
    if (milestones != milestones_)
        urgent_ = true;
    milestones_ = milestones;
    pending_ = local_ != synced_ || sent_.has_value();
    writeState();
}

void CloudSync::newGame() {
    replace_ = urgent_ = true;
}

bool CloudSync::progressIn(const std::string& text) const {
    const std::optional<SaveData> data = SaveFile::parse(text);
    return data && hasProgress_(data->progress);
}

void CloudSync::readState() {
    std::ifstream in(folder_ / "sync.json", std::ios::binary);
    if (!in)
        return;
    try {
        const json state = json::parse(in);
        base_ = state.value("baseRevision", 0LL);
        pending_ = state.value("pending", false);
        replace_ = state.value("replace", false);
        if (state.contains("sent")) {
            const json& sent = state["sent"];
            sent_ = Sent{sent.at("mutationId"), sent.at("data"), sent.value("replace", false)};
        }
    } catch (const std::exception&) {
        // Unreadable: the cloud copy is used.
        base_ = 0;
        pending_ = replace_ = false;
        sent_.reset();
    }
}

void CloudSync::writeState() const {
    json state{{"baseRevision", base_}, {"pending", pending_}, {"replace", replace_}};
    if (sent_)
        state["sent"] = {{"mutationId", sent_->mutationId}, {"data", sent_->data}, {"replace", sent_->replace}};
    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    const std::filesystem::path file = folder_ / "sync.json", temp = folder_ / "sync.json.tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out << state.dump();
        if (!out.flush())
            return;
    }
    std::filesystem::rename(temp, file, ec);
    if (!ec && storage_ && storage_->readable())
        storage_->commit();
}

} // namespace pp::account
