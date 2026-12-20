#include "progress/ProgressState.hpp"

#include <cstdio>

namespace pp {

std::string ProgressState::levelKey(const std::string& worldId, int levelNumber) {
    char num[16];
    std::snprintf(num, sizeof num, "%02d", levelNumber);
    return worldId + "/" + num;
}

void ProgressState::markLevelComplete(const std::string& worldId, int levelNumber) {
    completed_.insert(levelKey(worldId, levelNumber));
}

bool ProgressState::levelComplete(const std::string& worldId, int levelNumber) const {
    return completed_.count(levelKey(worldId, levelNumber)) > 0;
}

int ProgressState::completedCount(const WorldDef& world) const {
    int count = 0;
    for (int n = 1; n <= world.levelCount; ++n) {
        if (levelComplete(world.id, n))
            ++count;
    }
    return count;
}

bool ProgressState::worldUnlocked(const WorldDatabase& db, std::size_t worldIndex) const {
    if (debugUnlockAll || worldIndex == 0)
        return true;
    // A world opens when the previous world's last level (its boss) is complete.
    const WorldDef& prev = db.worlds().at(worldIndex - 1);
    return levelComplete(prev.id, prev.levelCount);
}

bool ProgressState::levelUnlocked(const WorldDef& world, int levelNumber) const {
    return debugUnlockAll || levelNumber <= 1 || levelComplete(world.id, levelNumber - 1);
}

bool ProgressState::recordCoin(const std::string& worldId, int levelNumber, int objectId,
                               int value) {
    const bool added = coinIds_[levelKey(worldId, levelNumber)].insert(objectId).second;
    if (added)
        coins_ += value;
    return added;
}

std::set<int> ProgressState::collectedCoins(const std::string& worldId, int levelNumber) const {
    const auto it = coinIds_.find(levelKey(worldId, levelNumber));
    return it == coinIds_.end() ? std::set<int>{} : it->second;
}

} // namespace pp