#pragma once
#include "gameplay/Abilities.hpp"
#include "world/WorldDatabase.hpp"

#include <cstddef>
#include <map>
#include <set>
#include <string>

namespace pp {

// Everything permanent about the player's journey. In memory for now;
// Stage 13 serializes it to JSON.
class ProgressState {
  public:
    // "bamboo_forest/01": the key used for completion and coin records.
    static std::string levelKey(const std::string& worldId, int levelNumber);

    Abilities& abilities() {
        return abilities_;
    }
    const Abilities& abilities() const {
        return abilities_;
    }

    // --- Completion ---
    void markLevelComplete(const std::string& worldId, int levelNumber);
    bool levelComplete(const std::string& worldId, int levelNumber) const;
    int completedCount(const WorldDef& world) const;

    // --- Unlock rules ---
    bool worldUnlocked(const WorldDatabase& db, std::size_t worldIndex) const;
    bool levelUnlocked(const WorldDef& world, int levelNumber) const;

    // --- Coins ---
    int coins() const {
        return coins_;
    }
    // Returns false if this coin was already recorded.
    bool recordCoin(const std::string& worldId, int levelNumber, int objectId, int value);
    std::set<int> collectedCoins(const std::string& worldId, int levelNumber) const;

    bool debugUnlockAll = false; // not saved

  private:
    Abilities abilities_;
    std::set<std::string> completed_;
    std::map<std::string, std::set<int>> coinIds_; // levelKey -> Tiled object ids
    int coins_ = 0;
};

} // namespace pp