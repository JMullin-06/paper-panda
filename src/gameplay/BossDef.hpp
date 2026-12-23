#pragma once
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace pp {

enum class AttackType { Charge, Slam, Rain, Leap, Tongue };

// How the boss is drawn (placeholder art, chosen per boss in bosses.json).
enum class BossLook { Warden, Frog };

// One boss attack. Times in seconds, distances in pixels. Only the fields of
// the attack's own type are used.
struct BossAttackDef {
    AttackType type = AttackType::Charge;
    float telegraph = 0.8f; // warning time before the attack
    int damage = 1;
    float recovery = 0.8f; // vulnerable time after the attack

    // charge
    float speed = 320.f;
    float wallStun = 1.4f; // stunned (and vulnerable) after hitting a wall
    float maxTime = 1.8f;

    // slam and leap
    float leapSpeedX = 300.f; // top horizontal speed of the leap
    float leapSpeedY = 540.f; // launch speed (up)
    float waveSpeed = 220.f;
    float waveHeight = 14.f;
    float waveWidth = 22.f;
    int waveDamage = 1;
    float waveLife = 2.f;

    // rain
    int count = 5;
    float stagger = 0.14f; // delay between spikes
    float fallSpeed = 400.f;
    float spikeWidth = 16.f;
    float spikeHeight = 36.f;

    // tongue
    float tongueReach = 260.f; // full length, measured from the front of the body
    float tongueThickness = 12.f;
    float tongueHeight = 28.f; // center line above the boss's feet
    float extendTime = 0.18f;
    float holdTime = 0.15f;
    float retractTime = 0.20f;
};

struct BossPhaseDef {
    float fromHealthFraction = 1.f; // active while health <= this fraction
    float speedScale = 1.f;
    float rest = 1.2f;                // pause between attacks
    std::vector<std::string> attacks; // keys into BossDef::attacks, cycled in order
};

struct BossDef {
    std::string id;
    std::string name;
    BossLook look = BossLook::Warden;
    int maxHealth = 200;
    float width = 56.f;
    float height = 56.f;
    unsigned char color[3] = {86, 120, 78};
    int contactDamage = 1;
    float introTime = 2.f;
    float deathTime = 2.f;
    std::unordered_map<std::string, BossAttackDef> attacks;
    std::vector<BossPhaseDef> phases; // sorted by descending fromHealthFraction
};

// Must outlive every Boss that uses it (bosses keep pointers into it).
class BossDatabase {
  public:
    // Throws std::runtime_error naming the file and the problem.
    static BossDatabase load(const std::filesystem::path& file);

    // nullptr if the id is unknown.
    const BossDef* find(const std::string& id) const;

  private:
    std::unordered_map<std::string, BossDef> defs_;
};

} // namespace pp