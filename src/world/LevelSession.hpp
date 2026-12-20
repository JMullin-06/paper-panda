#pragma once
#include "gameplay/Abilities.hpp"
#include "gameplay/AbilityInfo.hpp"
#include "gameplay/AbilityPickup.hpp"
#include "gameplay/Boomerang.hpp"
#include "gameplay/Boss.hpp"
#include "gameplay/BossDef.hpp"
#include "gameplay/Checkpoint.hpp"
#include "gameplay/Coin.hpp"
#include "gameplay/Enemy.hpp"
#include "gameplay/EnemyDef.hpp"
#include "gameplay/Player.hpp"
#include "gameplay/PlayerData.hpp"
#include "gameplay/TrainingDummy.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Particles.hpp"
#include "render/Renderer.hpp"
#include "world/Level.hpp"

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace pp {

// Everything that lives and dies with one loaded level: its physics world,
// the level geometry, the player and the objects spawned from the map.
// Replaced wholesale when changing levels.
class LevelSession {
  public:
    enum class Event {
        None,
        Respawned,
        ReachedExit,
        AbilityUnlocked,
        PlayerDied,
        CheckpointReached,
        BossDefeated
    };
    // `data` and `enemyDefs` must outlive the session.
    LevelSession(Renderer& renderer, const std::filesystem::path& mapFile, const PlayerData& data,
                 const EnemyDatabase& enemyDefs, const BossDatabase& bossDefs,
                 const Abilities& abilities, const std::set<int>& collectedCoins);
    // One fixed step: player -> physics -> objects -> combat -> rule checks.
    Event update(const InputManager& input, float dt);
    // Cosmetic-only step, used while gameplay is frozen (intro panel, death, level complete).
    void updateEffects(float dt) {
        particles_.update(dt);
    }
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
    const AbilityInfo* lastUnlocked() const {
        return lastUnlocked_;
    }

    struct CoinPickup {
        int objectId;
        int value;
    };
    // Coins collected since the last call (Game records them in ProgressState).
    std::vector<CoinPickup> takeNewCoins() {
        return std::exchange(newCoins_, {});
    }
    int coinsFound() const {
        return coinsFound_;
    } // includes coins from earlier visits
    int coinsTotal() const {
        return coinsTotal_;
    }

    Level& level() {
        return level_;
    }
    const Level& level() const {
        return level_;
    }
    Player& player() {
        return player_;
    }
    const Player& player() const {
        return player_;
    }

  private:
    std::vector<Coin> coins_;
    std::vector<CoinPickup> newCoins_;
    int coinsFound_ = 0;
    int coinsTotal_ = 0;

    bool updateBoss(float dt, const SDL_FRect& playerBox); // true on the tick the boss dies
    void applyCue(const Boss::Cue& cue);

    std::vector<Boss> bosses_; // zero or one
    SDL_FRect arena_{};
    std::vector<int> sealBlockers_;
    std::vector<SDL_FRect> sealRects_;
    bool fightStarted_ = false;
    bool bossHandled_ = false; // victory processed (seal opened, exit unlocked)

    struct Hazard {
        SDL_FRect rect;
        int damage;
    };
    struct Switch {
        SDL_FRect rect;
        std::string target; // id of the gate(s) it opens
        bool on = false;
        float flash = 0.f;
    };
    struct Gate {
        std::string id;
        SDL_FRect rect; // tile-aligned
        int blocker = -1;
        bool open = false;
        float openAmount = 0.f; // 0 closed .. 1 fully retracted (visual only)
    };

    void resolveSwordHits();
    void resolveBoomerangHits();
    void resolvePlayerDamage();
    void damagePlayer(int amount, float knockDir);
    void activateSwitch(Switch& s);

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
    ParticleSystem particles_;
    SDL_FPoint respawnFeet_{}; // level spawn until a checkpoint is touched
    float shake_ = 0.f;
    const AbilityInfo* lastUnlocked_ = nullptr;
};

} // namespace pp