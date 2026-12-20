#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace pp {

// Plain data describing one kind of enemy. Times in seconds, distances in pixels.
struct EnemyDef {
    std::string id;
    int maxHealth = 20;
    float width = 24.f;
    float height = 24.f;
    SDL_Color color{90, 140, 70, 255};

    int contactDamage = 1;
    int lungeDamage = 0; // damage during the attack's active window; 0 = use contactDamage

    float patrolSpeed = 40.f;
    float idleTime = 1.0f; // pause at spawn and after each patrol turn
    bool avoidLedges = true;

    float detectRange = 140.f;  // horizontal distance that triggers detection
    float detectHeight = 48.f;  // allowed vertical difference (feet to feet)
    float loseRange = 220.f;    // beyond this, the enemy gives up the chase
    float reactionTime = 0.35f; // length of the Detect state
    float chaseSpeed = 90.f;

    float attackRange = 0.f; // 0 = this enemy never attacks
    float attackWindup = 0.45f;
    float attackActive = 0.25f;
    float attackRecovery = 0.5f;
    float attackCooldown = 1.0f;
    float lungeSpeed = 260.f;

    float hurtStun = 0.25f;
    float knockbackResist = 0.f; // 0 = full knockback, 1 = immovable
    float deathTime = 0.5f;
};

// All enemy definitions, keyed by id. Must outlive every Enemy that uses it
// (enemies keep pointers into it).
class EnemyDatabase {
  public:
    // Throws std::runtime_error naming the file and the problem.
    static EnemyDatabase load(const std::filesystem::path& file);

    // nullptr if the id is unknown.
    const EnemyDef* find(const std::string& id) const;

  private:
    std::unordered_map<std::string, EnemyDef> defs_;
};

} // namespace pp