#pragma once
#include "gameplay/Abilities.hpp"
#include "progress/LevelRecord.hpp"
#include "world/WorldDatabase.hpp"
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace pp {

// Everything permanent about the player's journey; serialized by SaveFile.
class ProgressState {
public:
  // "bamboo_forest/01": the key used for per-level records.
  static std::string levelKey(const std::string& worldId, int levelNumber);

  Abilities& abilities() { return abilities_; }
  const Abilities& abilities() const { return abilities_; }

  // --- Completion ---
  void markLevelComplete(const std::string& worldId, int levelNumber);  // also clears the checkpoint
  bool levelComplete(const std::string& worldId, int levelNumber) const;
  int completedCount(const WorldDef& world) const;

  // --- Unlock rules ---
  bool worldUnlocked(const WorldDatabase& db, std::size_t worldIndex) const;
  bool levelUnlocked(const WorldDef& world, int levelNumber) const;

  // --- Per-level discoveries (return false if already recorded) ---
  int coins() const { return coins_; }
  bool recordCoin(const std::string& worldId, int levelNumber, int objectId, int value);
  bool recordSecret(const std::string& worldId, int levelNumber, int objectId);
  bool recordBrokenWall(const std::string& worldId, int levelNumber, int objectId);
  void markBossDefeated(const std::string& worldId, int levelNumber);
  void setCheckpoint(const std::string& worldId, int levelNumber, int objectId);
  // A copy of the level's record (empty if the level was never touched).
  LevelRecord levelProgress(const std::string& worldId, int levelNumber) const;

  // --- Continue ---
  void setLastPlayed(const std::string& worldId, int levelNumber) {
    lastPlayed_ = levelKey(worldId, levelNumber);
  }
  std::optional<std::pair<std::string, int>> lastPlayed() const;
  bool hasProgress() const;

  // --- Save/load support ---
  const std::map<std::string, LevelRecord>& records() const { return levels_; }
  void restoreRecord(const std::string& key, LevelRecord rec) { levels_[key] = std::move(rec); }
  void restoreCoins(int coins) { coins_ = coins; }
  const std::string& lastPlayedKey() const { return lastPlayed_; }
  void restoreLastPlayedKey(std::string key) { lastPlayed_ = std::move(key); }

  bool debugUnlockAll = false;  // not saved

private:
  Abilities abilities_;
  std::map<std::string, LevelRecord> levels_;
  int coins_ = 0;
  std::string lastPlayed_;
};

}  // namespace pp