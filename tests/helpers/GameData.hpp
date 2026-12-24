#pragma once
// Loads the shipped game data once per fixture, exactly as Game does at startup.
#include "gameplay/BossDef.hpp"
#include "gameplay/EnemyDef.hpp"
#include "gameplay/PlayerData.hpp"
#include "TestSupport.hpp"

namespace pp::test {

struct GameData {
    PlayerData player;
    EnemyDatabase enemies;
    BossDatabase bosses;

    GameData() {
        player.animations = AnimationSet::load(assetPath("data/panda_animations.json"));
        player.sword = SwordConfig::load(assetPath("data/weapons.json"));
        player.boomerang = BoomerangConfig::load(assetPath("data/weapons.json"));
        player.weapons = WeaponCatalog::load(assetPath("data/weapons.json"));
        enemies = EnemyDatabase::load(assetPath("data/enemies.json"));
        bosses = BossDatabase::load(assetPath("data/bosses.json"));
    }
};

} // namespace pp::test
