#pragma once
#include "gameplay/Abilities.hpp"
#include "gameplay/Loadout.hpp"
#include "progress/Items.hpp"
#include "progress/LevelRecord.hpp"
#include "world/WorldDatabase.hpp"
#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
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

  // --- Weapons: one equipped per slot (ownership comes from the abilities) ---
  const EquippedWeapons& equippedWeapons() const { return equippedWeapons_; }
  void equipWeapon(WeaponSlot slot, std::string id) {
    equippedWeapons_[static_cast<std::size_t>(slot)] = std::move(id);
  }

  // Equips a weapon in its own slot, only if its ability has been found.
  bool equipWeapon(const WeaponDef& weapon) {
    if (!abilities_.has(weapon.ability)) return false;
    equipWeapon(weapon.slot, weapon.id);
    return true;
  }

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

  // --- Currency: coins are a balance you can spend ---
  bool spendCoins(int amount) {
    if (amount < 0 || coins_ < amount) return false;
    coins_ -= amount;
    return true;
  }

  // --- Heart containers and relics ---
  bool recordHeart(const std::string& worldId, int levelNumber, int objectId);
  int heartCount() const;
  bool addRelic(const std::string& id) { return relics_.insert(id).second; }
  bool ownsRelic(const std::string& id) const { return relics_.count(id) > 0; }
  const std::set<std::string>& relics() const { return relics_; }

  // Relics are kept for good; the Ancient Shrine spends a balance of found minus spent.
  int relicsSpent() const { return relicsSpent_; }
  int relicBalance() const { return static_cast<int>(relics_.size()) - relicsSpent_; }
  bool spendRelics(int amount) {
    if (amount < 0 || amount > relicBalance()) return false;
    relicsSpent_ += amount;
    return true;
  }
  void restoreRelicsSpent(int spent) {  // after the relics themselves are restored
    relicsSpent_ = std::clamp(spent, 0, static_cast<int>(relics_.size()));
  }

  // --- Map pieces: dropped by island bosses, they open the way to the next island ---
  bool addMapPiece(const std::string& id) { return mapPieces_.insert(id).second; }
  // Adds the pieces this progress is owed: those a new game starts with (which do not count as
  // progress) and, for saves from before bosses dropped the next island's piece, the piece past
  // every island already completed. Safe to call again.
  void grantMapPieces(const WorldDatabase& db);
  // The piece the boss of this island drops: the next island's. Empty after the last one.
  static std::string bossMapPiece(const WorldDatabase& db, std::size_t worldIndex);
  bool ownsMapPiece(const std::string& id) const { return mapPieces_.count(id) > 0; }
  const std::set<std::string>& mapPieces() const { return mapPieces_; }
  // How many of the islands' pieces are on the Adventure Map.
  int mapPiecesFound(const WorldDatabase& db) const {
    return static_cast<int>(std::count_if(db.worlds().begin(), db.worlds().end(),
                                          [&](const WorldDef& w) { return ownsMapPiece(w.mapPiece); }));
  }
  // Picking up a boss's piece: owns it and completes the boss level (false if already owned).
  bool claimMapPiece(const std::string& worldId, int levelNumber, const std::string& pieceId);

  // Save migration: forget a world's per-level records (its levels were redesigned) but keep
  // the heart containers found there, since those are permanent upgrades.
  void resetWorldRecordsKeepingHearts(const std::string& worldId);

  // --- Upgrades and cosmetics ---
  int upgradeLevel(const std::string& id) const;
  void setUpgradeLevel(const std::string& id, int level) { upgrades_[id] = level; }
  const std::map<std::string, int>& upgrades() const { return upgrades_; }
  bool ownsCosmetic(const std::string& id) const { return cosmetics_.count(id) > 0; }
  void addCosmetic(const std::string& id) { cosmetics_.insert(id); }
  const std::set<std::string>& cosmetics() const { return cosmetics_; }
  const std::string& equippedCosmetic() const { return equipped_; }
  void equipCosmetic(std::string id) { equipped_ = std::move(id); }  // "" = default fur

  // What the player brings into a level.
  Loadout loadout(int baseMaxHealth, const ItemDatabase& items) const;

  bool debugUnlockAll = false;  // not saved

private:
  Abilities abilities_;
  EquippedWeapons equippedWeapons_ = defaultEquippedWeapons();
  std::map<std::string, LevelRecord> levels_;
  int coins_ = 0;
  std::string lastPlayed_;
  std::set<std::string> relics_;
  int relicsSpent_ = 0;
  std::set<std::string> mapPieces_;
  std::set<std::string> startingPieces_;  // held from the start; see hasProgress()
  std::map<std::string, int> upgrades_;
  std::set<std::string> cosmetics_;
  std::string equipped_;
};

}  // namespace pp