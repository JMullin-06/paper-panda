#include "progress/Items.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

const MapPieceDef* ItemDatabase::mapPiece(const std::string& id) const {
  for (const MapPieceDef& m : mapPieces_) {
    if (m.id == id) return &m;
  }
  return nullptr;
}

const RelicDef* ItemDatabase::relic(const std::string& id) const {
  for (const RelicDef& r : relics_) {
    if (r.id == id) return &r;
  }
  return nullptr;
}

const CosmeticDef* ItemDatabase::cosmetic(const std::string& id) const {
  for (const CosmeticDef& c : cosmetics_) {
    if (c.id == id) return &c;
  }
  return nullptr;
}

ItemDatabase ItemDatabase::load(const std::filesystem::path& file) {
  ItemDatabase db;
  std::ifstream in(file);
  if (!in) {
    std::fprintf(stderr, "items: cannot open '%s'; the shop will be empty\n", file.string().c_str());
    return db;
  }

  json root;
  try {
    root = json::parse(in);
  } catch (const json::parse_error& e) {
    throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
  }

  const std::string where = file.string();
  try {
    if (root.contains("relics")) {
      for (const json& r : root["relics"]) {
        RelicDef d;
        d.id = r.at("id").get<std::string>();
        d.name = r.value("name", d.id);
        d.description = r.value("description", std::string{});
        db.relics_.push_back(std::move(d));
      }
    }
    if (root.contains("mapPieces")) {
      for (const json& m : root["mapPieces"]) {
        MapPieceDef d;
        d.id = m.at("id").get<std::string>();
        d.name = m.value("name", d.id);
        d.description = m.value("description", std::string{});
        db.mapPieces_.push_back(std::move(d));
      }
    }
    if (root.contains("upgrades")) {
      for (const json& u : root["upgrades"]) {
        UpgradeDef d;
        d.id = u.at("id").get<std::string>();
        d.name = u.value("name", d.id);
        d.description = u.value("description", std::string{});
        const std::string effect = u.value("effect", std::string{});
        if (effect == "swordDamage") d.effect = UpgradeDef::Effect::SwordDamage;
        else if (effect == "boomerangDamage") d.effect = UpgradeDef::Effect::BoomerangDamage;
        else throw std::runtime_error(where + ": upgrade '" + d.id + "' has unknown effect '" + effect +
                                      "' (swordDamage or boomerangDamage)");
        d.perLevel = u.value("perLevel", 1);
        d.prices = u.at("prices").get<std::vector<int>>();
        const bool badPrice = std::any_of(d.prices.begin(), d.prices.end(), [](int p) { return p < 0; });
        if (d.prices.empty() || d.perLevel < 1 || badPrice) {
          throw std::runtime_error(where + ": upgrade '" + d.id + "' needs prices >= 0 and perLevel >= 1");
        }
        db.upgrades_.push_back(std::move(d));
      }
    }
    if (root.contains("cosmetics")) {
      for (const json& c : root["cosmetics"]) {
        CosmeticDef d;
        d.id = c.at("id").get<std::string>();
        d.name = c.value("name", d.id);
        d.price = std::max(0, c.value("price", 0));
        const json& t = c.at("tint");
        if (!t.is_array() || t.size() != 3) {
          throw std::runtime_error(where + ": cosmetic '" + d.id + "': 'tint' must be [r, g, b]");
        }
        d.tint = SDL_Color{static_cast<Uint8>(std::clamp(t[0].get<int>(), 0, 255)),
                           static_cast<Uint8>(std::clamp(t[1].get<int>(), 0, 255)),
                           static_cast<Uint8>(std::clamp(t[2].get<int>(), 0, 255)), 255};
        db.cosmetics_.push_back(std::move(d));
      }
    }
  } catch (const json::exception& e) {
    throw std::runtime_error(where + ": malformed item data: " + e.what());
  }
  return db;
}

}  // namespace pp