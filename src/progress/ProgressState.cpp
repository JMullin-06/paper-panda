#include "progress/ProgressState.hpp"
#include <algorithm>
#include <charconv>
#include <cstdio>

namespace pp {

std::string ProgressState::levelKey(const std::string& worldId, int levelNumber) {
  char num[16];
  std::snprintf(num, sizeof num, "%02d", levelNumber);
  return worldId + "/" + num;
}

void ProgressState::markLevelComplete(const std::string& worldId, int levelNumber) {
  LevelRecord& r = levels_[levelKey(worldId, levelNumber)];
  r.complete = true;
  r.checkpoint = -1;  // a replay starts from the beginning
}

std::string ProgressState::bossMapPiece(const WorldDatabase& db, std::size_t worldIndex) {
  return worldIndex + 1 < db.worlds().size() ? db.worlds()[worldIndex + 1].mapPiece : std::string{};
}

void ProgressState::grantMapPieces(const WorldDatabase& db) {
  for (std::size_t i = 0; i < db.worlds().size(); ++i) {
    const WorldDef& w = db.worlds()[i];
    if (w.startsCharted && !w.mapPiece.empty()) {
      startingPieces_.insert(w.mapPiece);
      addMapPiece(w.mapPiece);
    }
    const std::string next = bossMapPiece(db, i);
    if (!next.empty() && levelComplete(w.id, w.levelCount)) addMapPiece(next);
  }
}

bool ProgressState::claimMapPiece(const std::string& worldId, int levelNumber, const std::string& pieceId) {
  markLevelComplete(worldId, levelNumber);
  return addMapPiece(pieceId);
}

bool ProgressState::levelComplete(const std::string& worldId, int levelNumber) const {
  const auto it = levels_.find(levelKey(worldId, levelNumber));
  return it != levels_.end() && it->second.complete;
}

int ProgressState::completedCount(const WorldDef& world) const {
  int count = 0;
  for (int n = 1; n <= world.levelCount; ++n) {
    if (levelComplete(world.id, n)) ++count;
  }
  return count;
}

bool ProgressState::worldUnlocked(const WorldDatabase& db, std::size_t worldIndex) const {
  if (debugUnlockAll || worldIndex == 0) return true;
  const WorldDef& world = db.worlds().at(worldIndex);
  // A world opens with its own map piece, which its predecessor's boss drops. Worlds that
  // define no piece fall back to "the previous world's last level (its boss) is complete".
  if (!world.mapPiece.empty()) return ownsMapPiece(world.mapPiece);
  const WorldDef& prev = db.worlds()[worldIndex - 1];
  return levelComplete(prev.id, prev.levelCount);
}

bool ProgressState::levelUnlocked(const WorldDef& world, int levelNumber) const {
  return debugUnlockAll || levelNumber <= 1 || levelComplete(world.id, levelNumber - 1);
}

bool ProgressState::recordCoin(const std::string& worldId, int levelNumber, int objectId, int value) {
  const bool added = levels_[levelKey(worldId, levelNumber)].coins.insert(objectId).second;
  if (added) coins_ += value;
  return added;
}

bool ProgressState::recordSecret(const std::string& worldId, int levelNumber, int objectId) {
  return levels_[levelKey(worldId, levelNumber)].secrets.insert(objectId).second;
}

bool ProgressState::recordBrokenWall(const std::string& worldId, int levelNumber, int objectId) {
  return levels_[levelKey(worldId, levelNumber)].brokenWalls.insert(objectId).second;
}

void ProgressState::markBossDefeated(const std::string& worldId, int levelNumber) {
  levels_[levelKey(worldId, levelNumber)].bossDefeated = true;
}

void ProgressState::setCheckpoint(const std::string& worldId, int levelNumber, int objectId) {
  levels_[levelKey(worldId, levelNumber)].checkpoint = objectId;
}

LevelRecord ProgressState::levelProgress(const std::string& worldId, int levelNumber) const {
  const auto it = levels_.find(levelKey(worldId, levelNumber));
  return it == levels_.end() ? LevelRecord{} : it->second;
}

std::optional<std::pair<std::string, int>> ProgressState::lastPlayed() const {
  const std::size_t slash = lastPlayed_.rfind('/');
  if (slash == std::string::npos || slash == 0 || slash + 1 >= lastPlayed_.size()) return std::nullopt;
  int level = 0;
  const char* begin = lastPlayed_.data() + slash + 1;
  const char* end = lastPlayed_.data() + lastPlayed_.size();
  const auto [ptr, ec] = std::from_chars(begin, end, level);
  if (ec != std::errc{} || ptr != end || level < 1) return std::nullopt;
  return std::make_pair(lastPlayed_.substr(0, slash), level);
}

bool ProgressState::hasProgress() const {
  return !levels_.empty() || coins_ > 0 || !lastPlayed_.empty() || abilities_.sword ||
         abilities_.doubleJump || abilities_.boomerang ||
         std::any_of(mapPieces_.begin(), mapPieces_.end(),
                     [&](const std::string& id) { return startingPieces_.count(id) == 0; });
}

void ProgressState::resetWorldRecordsKeepingHearts(const std::string& worldId) {
  const std::string prefix = worldId + "/";
  for (auto it = levels_.begin(); it != levels_.end();) {
    if (it->first.compare(0, prefix.size(), prefix) != 0) {
      ++it;
      continue;
    }
    LevelRecord kept;
    kept.hearts = it->second.hearts;
    if (kept.hearts.empty()) it = levels_.erase(it);
    else (it++)->second = std::move(kept);
  }
  if (lastPlayed_.compare(0, prefix.size(), prefix) == 0) lastPlayed_.clear();
}

bool ProgressState::recordHeart(const std::string& worldId, int levelNumber, int objectId) {
  return levels_[levelKey(worldId, levelNumber)].hearts.insert(objectId).second;
}

int ProgressState::heartCount() const {
  int n = 0;
  for (const auto& [key, rec] : levels_) n += static_cast<int>(rec.hearts.size());
  return n;
}

int ProgressState::upgradeLevel(const std::string& id) const {
  const auto it = upgrades_.find(id);
  return it == upgrades_.end() ? 0 : it->second;
}

Loadout ProgressState::loadout(int baseMaxHealth, const ItemDatabase& items) const {
  Loadout l;
  l.abilities = abilities_;
  l.equippedWeapons = equippedWeapons_;
  l.maxHealth = baseMaxHealth + heartCount();
  l.relics = relics_;
  for (const UpgradeDef& u : items.upgrades()) {
    const int bonus = upgradeLevel(u.id) * u.perLevel;
    switch (u.effect) {
      case UpgradeDef::Effect::SwordDamage: l.swordDamageBonus += bonus; break;
      case UpgradeDef::Effect::BoomerangDamage: l.boomerangDamageBonus += bonus; break;
    }
  }
  return l;
}

}  // namespace pp