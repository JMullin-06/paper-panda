#pragma once
#include "gameplay/Abilities.hpp"
#include "gameplay/WeaponInventory.hpp"
#include <set>
#include <string>

namespace pp {

// Everything the player brings into a level: what they can do and how strong they are.
struct Loadout {
  Abilities abilities;
  EquippedWeapons equippedWeapons = defaultEquippedWeapons();
  int maxHealth = 5;
  int swordDamageBonus = 0;      // added to every sword hit
  int boomerangDamageBonus = 0;  // added to every boomerang hit
  std::set<std::string> relics;  // owned relic ids: a level doesn't spawn relics you already have
};

}  // namespace pp