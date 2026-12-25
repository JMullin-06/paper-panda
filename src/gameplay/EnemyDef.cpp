#include "gameplay/EnemyDef.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

const EnemyDef* EnemyDatabase::find(const std::string& id) const {
  const auto it = defs_.find(id);
  return it == defs_.end() ? nullptr : &it->second;
}

EnemyDatabase EnemyDatabase::load(const std::filesystem::path& file) {
  std::ifstream in(file);
  if (!in) throw std::runtime_error("Cannot open '" + file.string() + "'");

  json root;
  try {
    root = json::parse(in);
  } catch (const json::parse_error& e) {
    throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
  }

  const std::string where = file.string();
  EnemyDatabase db;
  try {
    for (const auto& [id, e] : root.at("enemies").items()) {
      EnemyDef d;
      d.id = id;
      d.maxHealth = e.value("maxHealth", d.maxHealth);
      d.width = e.value("width", d.width);
      d.height = e.value("height", d.height);
      d.contactDamage = e.value("contactDamage", d.contactDamage);
      d.lungeDamage = e.value("lungeDamage", d.lungeDamage);
      d.patrolSpeed = e.value("patrolSpeed", d.patrolSpeed);
      d.idleTime = e.value("idleTime", d.idleTime);
      d.avoidLedges = e.value("avoidLedges", d.avoidLedges);
      d.detectRange = e.value("detectRange", d.detectRange);
      d.detectHeight = e.value("detectHeight", d.detectHeight);
      d.loseRange = e.value("loseRange", d.loseRange);
      d.reactionTime = e.value("reactionTime", d.reactionTime);
      d.chaseSpeed = e.value("chaseSpeed", d.chaseSpeed);
      d.attackRange = e.value("attackRange", d.attackRange);
      d.attackWindup = e.value("attackWindup", d.attackWindup);
      d.attackActive = e.value("attackActive", d.attackActive);
      d.attackRecovery = e.value("attackRecovery", d.attackRecovery);
      d.attackCooldown = e.value("attackCooldown", d.attackCooldown);
      d.lungeSpeed = e.value("lungeSpeed", d.lungeSpeed);
      d.hurtStun = e.value("hurtStun", d.hurtStun);
      d.knockbackResist = e.value("knockbackResist", d.knockbackResist);
      d.deathTime = e.value("deathTime", d.deathTime);
      d.flying = e.value("flying", d.flying);
      d.hoverAmplitude = e.value("hoverAmplitude", d.hoverAmplitude);
      d.hoverSpeed = e.value("hoverSpeed", d.hoverSpeed);
      d.shootRange = e.value("shootRange", d.shootRange);
      d.projectileSpeed = e.value("projectileSpeed", d.projectileSpeed);
      d.projectileDamage = e.value("projectileDamage", d.projectileDamage);
      d.projectileSize = e.value("projectileSize", d.projectileSize);
      d.projectileLife = e.value("projectileLife", d.projectileLife);
      d.armor = e.value("armor", d.armor);
      d.shielded = e.value("shielded", d.shielded);

      const std::string look = e.value("look", std::string("beetle"));
      const auto parsed = parseEnemyLook(look);
      if (!parsed) {
        throw std::runtime_error(where + ": enemy '" + id + "': unknown look '" + look + "'");
      }
      d.look = *parsed;

      if (e.contains("color")) {
        const json& c = e["color"];
        if (!c.is_array() || c.size() != 3) {
          throw std::runtime_error(where + ": enemy '" + id + "': 'color' must be [r, g, b]");
        }
        d.color = SDL_Color{static_cast<Uint8>(c[0].get<int>()), static_cast<Uint8>(c[1].get<int>()),
                            static_cast<Uint8>(c[2].get<int>()), 255};
      }

      if (d.maxHealth <= 0 || d.width <= 0.f || d.height <= 0.f || d.patrolSpeed < 0.f ||
          d.chaseSpeed < 0.f || d.attackRange < 0.f || d.deathTime <= 0.f ||
          d.knockbackResist < 0.f || d.knockbackResist > 1.f) {
        throw std::runtime_error(where + ": enemy '" + id + "' has an invalid value");
      }
      if (d.attackRange > 0.f && (d.attackActive <= 0.f || d.lungeSpeed <= 0.f)) {
        throw std::runtime_error(where + ": enemy '" + id +
                                 "' attacks, so attackActive and lungeSpeed must be positive");
      }
      if (d.shootRange > 0.f && (d.attackRange > 0.f || d.projectileSpeed <= 0.f ||
                                 d.projectileSize <= 0.f || d.projectileLife <= 0.f)) {
        throw std::runtime_error(where + ": enemy '" + id +
                                 "' cannot mix a melee lunge and a ranged attack, and needs positive projectile values");
      }
      if (d.armor < 0 || d.hoverSpeed < 0.f || d.hoverAmplitude < 0.f || d.projectileDamage < 0) {
        throw std::runtime_error(where + ": enemy '" + id + "' has an invalid armor, hover or projectile value");
      }
      db.defs_.emplace(id, std::move(d));
    }
  } catch (const json::exception& e) {
    throw std::runtime_error(where + ": malformed enemy data: " + e.what());
  }
  if (db.defs_.empty()) throw std::runtime_error(where + ": no enemies defined");
  return db;
}

}  // namespace pp