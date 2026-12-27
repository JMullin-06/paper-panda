#pragma once
#include "gameplay/Abilities.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace pp {

enum class WeaponSlot : std::size_t { Melee, Ranged, Magic };
constexpr std::size_t kWeaponSlots = 3;

// Stable ids used in weapons.json and the save file.
inline constexpr std::array<const char*, kWeaponSlots> kWeaponSlotIds = {"melee", "ranged", "magic"};

// The equipped weapon id of each slot ("" = nothing).
using EquippedWeapons = std::array<std::string, kWeaponSlots>;
inline EquippedWeapons defaultEquippedWeapons() {
    return {"sword", "boomerang", ""};
}

struct WeaponDef {
    std::string id;
    std::string name;
    WeaponSlot slot = WeaponSlot::Melee;
    std::string ability; // owning this ability means owning the weapon
};

// Every weapon in the game (weapons.json, "catalog").
class WeaponCatalog {
  public:
    static WeaponCatalog load(const std::filesystem::path& file); // throws on a bad file

    const WeaponDef* find(std::string_view id) const;
    // The weapon `id` if it belongs in `slot`, otherwise the slot's first weapon (or null).
    const WeaponDef* resolve(WeaponSlot slot, std::string_view id) const;

    // Every weapon that goes in `slot`, in file order.
    std::vector<const WeaponDef*> inSlot(WeaponSlot slot) const;

  private:
    std::vector<WeaponDef> weapons_;
};

// What the player carries: one equipped weapon per slot, and which slot is active.
// Ownership is not stored here; it always comes from the abilities.
class WeaponInventory {
  public:
    EquippedWeapons equipped = defaultEquippedWeapons();

    WeaponSlot active() const {
        return active_;
    }
    const WeaponDef* weapon(const WeaponCatalog& catalog, WeaponSlot slot) const {
        return catalog.resolve(slot, equipped[static_cast<std::size_t>(slot)]);
    }
    // True if the slot holds a weapon the player owns.
    bool available(const WeaponCatalog& catalog, WeaponSlot slot, const Abilities& abilities) const;
    // Makes `slot` active. Returns false (and changes nothing) if it is unavailable or already active.
    bool select(const WeaponCatalog& catalog, WeaponSlot slot, const Abilities& abilities);
    // If the active slot holds nothing usable, moves to the first one that does.
    void settle(const WeaponCatalog& catalog, const Abilities& abilities);

  private:
    WeaponSlot active_ = WeaponSlot::Melee;
};

} // namespace pp
