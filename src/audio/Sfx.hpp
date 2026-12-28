#pragma once
#include <array>
#include <cstddef>

namespace pp {

// Every sound effect gameplay code can request. Gameplay pushes these as cues;
// Game plays them. Add a value here AND its id below AND an entry in sounds.json.
enum class Sfx : std::size_t {
  Jump, DoubleJump, Land, SwordSwing, Hit, Clink, EnemyDie, EnemyShoot, ProjectileBreak,
  Throw, Catch, Hurt, Death, Coin, AbilityUnlock, Checkpoint, SwitchOn, GateOpen,
  WallBreak, SecretFound, BossRoar, BossLand, BossWallHit, BossSpike, BossDeath,
  BossDefeated, LevelComplete, MenuMove, MenuSelect, MenuBack, Step, Sail, Equip,
  Count
};
inline constexpr std::size_t kSfxCount = static_cast<std::size_t>(Sfx::Count);

// Keys in sounds.json, in the same order as the enum.
inline constexpr std::array<const char*, kSfxCount> kSfxIds = {
    "jump",       "doubleJump", "land",        "swordSwing",   "hit",
    "clink",      "enemyDie",   "enemyShoot",  "projectileBreak",
    "throw",      "catch",      "hurt",        "death",        "coin",
    "abilityUnlock", "checkpoint", "switchOn", "gateOpen",
    "wallBreak",  "secretFound", "bossRoar",   "bossLand",     "bossWallHit",
    "bossSpike",  "bossDeath",  "bossDefeated", "levelComplete",
    "menuMove",   "menuSelect", "menuBack",   "step",         "sail",
    "equip"};

}  // namespace pp