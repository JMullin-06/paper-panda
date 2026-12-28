#include "gameplay/WeaponInventory.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <stdexcept>

namespace pp {

WeaponCatalog WeaponCatalog::load(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("cannot open '" + file.string() + "'");
    const nlohmann::json root = nlohmann::json::parse(in);

    WeaponCatalog out;
    for (const nlohmann::json& w : root.at("catalog")) {
        WeaponDef def;
        def.id = w.at("id").get<std::string>();
        def.name = w.at("name").get<std::string>();
        def.ability = w.at("ability").get<std::string>();
        const std::string slot = w.at("slot").get<std::string>();
        std::size_t i = 0;
        while (i < kWeaponSlots && slot != kWeaponSlotIds[i])
            ++i;
        if (i == kWeaponSlots)
            throw std::runtime_error(file.string() + ": weapon '" + def.id + "' has unknown slot '" + slot + "'");
        def.slot = static_cast<WeaponSlot>(i);
        if (!Abilities::isKnown(def.ability))
            throw std::runtime_error(file.string() + ": weapon '" + def.id + "' needs unknown ability '" +
                                     def.ability + "'");
        if (out.find(def.id))
            throw std::runtime_error(file.string() + ": duplicate weapon '" + def.id + "'");
        out.weapons_.push_back(std::move(def));
    }
    return out;
}

const WeaponDef* WeaponCatalog::find(std::string_view id) const {
    for (const WeaponDef& w : weapons_)
        if (w.id == id)
            return &w;
    return nullptr;
}

const WeaponDef* WeaponCatalog::resolve(WeaponSlot slot, std::string_view id) const {
    if (const WeaponDef* w = find(id); w && w->slot == slot)
        return w;
    for (const WeaponDef& w : weapons_)
        if (w.slot == slot)
            return &w;
    return nullptr;
}

std::vector<const WeaponDef*> WeaponCatalog::inSlot(WeaponSlot slot) const {
    std::vector<const WeaponDef*> out;
    for (const WeaponDef& w : weapons_)
        if (w.slot == slot)
            out.push_back(&w);
    return out;
}

bool WeaponInventory::available(const WeaponCatalog& catalog, WeaponSlot slot, const Abilities& abilities) const {
    const WeaponDef* w = weapon(catalog, slot);
    return w && abilities.has(w->ability);
}

bool WeaponInventory::select(const WeaponCatalog& catalog, WeaponSlot slot, const Abilities& abilities) {
    if (slot == active_ || !available(catalog, slot, abilities))
        return false;
    active_ = slot;
    return true;
}

void WeaponInventory::settle(const WeaponCatalog& catalog, const Abilities& abilities) {
    if (available(catalog, active_, abilities))
        return;
    for (std::size_t i = 0; i < kWeaponSlots; ++i) {
        const auto slot = static_cast<WeaponSlot>(i);
        if (available(catalog, slot, abilities)) {
            active_ = slot;
            return;
        }
    }
}

} // namespace pp
