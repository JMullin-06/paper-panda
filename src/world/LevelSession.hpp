#pragma once
#include "world/LevelProps.hpp"
#include "render/CombatFx.hpp"
#include "audio/Sfx.hpp"
#include "gameplay/AbilityInfo.hpp"
#include "gameplay/AbilityPickup.hpp"
#include "gameplay/Abilities.hpp"
#include "gameplay/Boomerang.hpp"
#include "gameplay/Breakable.hpp"
#include "gameplay/Collectible.hpp"
#include "gameplay/Loadout.hpp"
#include "gameplay/MapPiecePickup.hpp"
#include "gameplay/Checkpoint.hpp"
#include "gameplay/Enemy.hpp"
#include "gameplay/EnemyDef.hpp"
#include "gameplay/Platform.hpp"
#include "gameplay/Player.hpp"
#include "gameplay/PlayerData.hpp"
#include "gameplay/Projectile.hpp"
#include "gameplay/TrainingDummy.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "progress/LevelRecord.hpp"
#include "render/Particles.hpp"
#include "render/Renderer.hpp"
#include "world/Hint.hpp"
#include "world/Level.hpp"
#include <filesystem>
#include <string>
#include <vector>
#include "gameplay/Coin.hpp"
#include <set>
#include <utility>
#include "gameplay/Boss.hpp"
#include "gameplay/BossDef.hpp"
#include <optional>


namespace pp {

// Everything that lives and dies with one loaded level: its physics world,
// the level geometry, the player and the objects spawned from the map.
// Replaced wholesale when changing levels.
class LevelSession {
public:
  enum class Event { None, Respawned, ReachedExit, AbilityUnlocked, PlayerDied, CheckpointReached,
                     BossDefeated, SecretFound, ItemFound,
                     MapPieceCollected };
  // `data` and `enemyDefs` must outlive the session.
  LevelSession(Renderer& renderer, const std::filesystem::path& mapFile, const PlayerData& data,
               const EnemyDatabase& enemyDefs, const BossDatabase& bossDefs,
               const Loadout& loadout, const LevelRecord& record);
  // The island boss of this level still owes the player a map piece. It drops when the boss
  // falls (or is already waiting, if the boss was beaten earlier but the piece was left behind).
  // The exit stays shut until it is collected. Call once, right after construction.
  void setMapPieceReward(std::string id);
  bool mapPiecePending() const { return !mapPieceId_.empty() && !mapPieceTaken_; }
  const std::string& mapPieceId() const { return mapPieceId_; }
  // Where the dropped piece is, while it is lying in the level.
  std::optional<SDL_FPoint> mapPiecePosition() const {
    if (!mapPiece_) return std::nullopt;
    return mapPiece_->feet();
  }
  // One fixed step: player -> physics -> objects -> combat -> rule checks.
  Event update(const InputManager& input, float dt);
  // Lever-to-gate sparks currently in flight.
  std::size_t linkPulseCount() const { return pulses_.size(); }
  // Cosmetic-only step, used while gameplay is frozen (intro panel, death, level complete).
  void updateEffects(float dt) { particles_.update(dt); updateImpacts(dt); level_.update(dt); }
  // After a death: revive the player at the respawn point and reset every enemy.
  void respawnPlayer();

    struct BossStatus {
    std::string name;
    float fraction;
    float reveal;
    int phase;
    int phaseCount;
  };
  // Present while a boss fight is under way (hidden once the boss is defeated).
  std::optional<BossStatus> bossStatus() const;
  // The area the camera must stay inside: the arena during a boss fight, else the whole level.
  SDL_FRect cameraBounds() const;

  void render(Renderer& r, const Camera& cam, const SpriteSheet& playerSheet, float alpha,
              bool debugBoxes) const;

  // Strongest screen-shake amplitude requested since the last call (0 = none).
  float consumeShake() {
    const float s = shake_;
    shake_ = 0.f;
    return s;
  }
  // Set by the most recent Event::AbilityUnlocked.
  const AbilityInfo* lastUnlocked() const { return lastUnlocked_; }

    struct CoinPickup {
    int objectId;
    int value;
  };
  // Coins collected since the last call (Game records them in ProgressState).
  std::vector<CoinPickup> takeNewCoins() { return std::exchange(newCoins_, {}); }
  int coinsFound() const { return coinsFound_; }  // includes coins from earlier visits
  int coinsTotal() const { return coinsTotal_; }
  // Discoveries since the last call (Game records them in ProgressState).
  // Sound cues raised since the last call: the session's own plus the player's.
  std::vector<Sfx> takeSfx() {
    std::vector<Sfx> out = std::exchange(sfx_, {});
    for (const Sfx s : player_.takeSfx()) out.push_back(s);
    return out;
  }
  // Re-applies upgrade bonuses mid-level (after buying in the shop from the pause menu).
  void applyLoadout(const Loadout& loadout) {
    player_.weapons().equipped = loadout.equippedWeapons;  // the active slot is kept
    player_.setDamageBonus(loadout.swordDamageBonus);
    boomerang_.setDamageBonus(loadout.boomerangDamageBonus);
  }
  std::vector<int> takeNewHearts() { return std::exchange(newHearts_, {}); }
  std::vector<std::string> takeNewRelics() { return std::exchange(newRelics_, {}); }
  const std::string& itemMessage() const { return itemMessage_; }  // set by Event::ItemFound
  std::vector<int> takeNewSecrets() { return std::exchange(newSecrets_, {}); }
  std::vector<int> takeNewBrokenWalls() { return std::exchange(newWalls_, {}); }
  std::optional<int> takeNewCheckpoint() { return std::exchange(newCheckpoint_, std::nullopt); }
  int secretsFound() const {
    int n = 0;
    for (const Secret& s : secrets_) n += s.found ? 1 : 0;
    return n;
  }
  // The teaching message under the player right now, or nullptr (raw text, see expandHintText).
  const std::string* activeHint() const;
  // True while the exit is locked because enemies are still alive (see needsEnemiesDefeated).
  bool exitWaitingForEnemies() const;
  int secretsTotal() const { return static_cast<int>(secrets_.size()); }

  Level& level() { return level_; }
  const Level& level() const { return level_; }
  Player& player() { return player_; }
  std::vector<Enemy>& enemies() { return enemies_; }
  const Boomerang& boomerang() const { return boomerang_; }
  const Player& player() const { return player_; }

private:

  std::vector<Coin> coins_;
  std::vector<CoinPickup> newCoins_;
  std::vector<Sfx> sfx_;
  std::vector<Collectible> collectibles_;
  std::vector<int> newHearts_;
  std::vector<std::string> newRelics_;
  std::string itemMessage_;
  std::vector<int> newSecrets_;
  std::vector<int> newWalls_;
  std::optional<int> newCheckpoint_;
  int coinsFound_ = 0;
  int coinsTotal_ = 0;

    bool updateBoss(float dt, const SDL_FRect& playerBox);  // true on the tick the boss dies
  void applyCue(const Boss::Cue& cue);

  std::vector<Boss> bosses_;  // zero or one
  std::string mapPieceId_;                 // empty: no reward in this session
  std::optional<MapPiecePickup> mapPiece_;  // present once dropped, until collected
  bool mapPieceTaken_ = false;
  bool bossBeatenBefore_ = false;  // from the save record
  bool bossKillCued_ = false;      // the killing-blow sting has played
  SDL_FRect arena_{};
  std::vector<int> sealBlockers_;
  std::vector<SDL_FRect> sealRects_;
  bool fightStarted_ = false;
  bool bossHandled_ = false;  // victory processed (seal opened, exit unlocked)
  
  struct Hazard {
    SDL_FRect rect;
    int damage;
  };
  struct Switch {
    SDL_FRect rect;
    std::string target;  // id of the gate(s) it opens
    bool on = false;
    float flash = 0.f;
    // Extra hit width on each side of the drawn lever (the Tiled property "reach").
  float reach = 0.f;
  SDL_FRect hitRect() const { return {rect.x - reach, rect.y, rect.w + 2.f * reach, rect.h}; }
};
  struct Gate {
    std::string id;
    SDL_FRect rect;  // tile-aligned
    int blocker = -1;
    bool open = false;
    float openAmount = 0.f;  // 0 closed .. 1 fully retracted (visual only)
  };
  struct Secret {
    SDL_FRect rect;
    float cover = 1.f;  // 1 = fully hidden, fades to 0 once found
    bool found = false;
    int id = 0;
  };

  void resolveSwordHits();
  void resolveBoomerangHits();
  void processBreakables();
  void resolvePlayerDamage();
  void applyFx(const FxCue& fx);
  void damagePlayer(int amount, float knockDir);
  void activateSwitch(Switch& s);
  void updateImpacts(float dt);

  // Declaration order is destruction order in reverse:
  // player's body, then the level's bodies, then the physics world.
  PhysicsWorld physics_;
  Level level_;
  Player player_;
  Boomerang boomerang_;

  std::vector<AbilityPickup> pickups_;
  std::vector<TrainingDummy> dummies_;
  std::vector<Enemy> enemies_;
  std::vector<Hazard> hazards_;
  std::vector<Checkpoint> checkpoints_;
  std::vector<Switch> switches_;
  std::vector<Gate> gates_;
  std::vector<props::LinkPulse> pulses_;
  std::vector<Platform> platforms_;
  std::vector<Breakable> breakables_;
  std::vector<Projectile> projectiles_;
  std::vector<Secret> secrets_;
  std::vector<Hint> hints_;
  float clock_ = 0.f;            // seconds of level time, for looping visuals
  bool exitNeedsClear_ = false;  // LevelExit property needsEnemiesDefeated
  ParticleSystem particles_;
  std::vector<fx::Impact> impacts_;
  static constexpr float kCatchRingTime = 0.2f;
  float catchTime_ = kCatchRingTime;  // counts up from 0 after each catch
  SDL_FPoint respawnFeet_{};  // level spawn until a checkpoint is touched
  float shake_ = 0.f;
  const AbilityInfo* lastUnlocked_ = nullptr;
};

}  // namespace pp