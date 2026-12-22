#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <string>
#include <vector>

namespace pp {

struct RelicDef {
  std::string id;
  std::string name;
  std::string description;
};

// A piece of the ancient map; the boss of each island drops one.
struct MapPieceDef {
  std::string id;
  std::string name;
  std::string description;
};

struct UpgradeDef {
  enum class Effect { SwordDamage, BoomerangDamage };
  std::string id;
  std::string name;
  std::string description;
  Effect effect = Effect::SwordDamage;
  int perLevel = 1;         // bonus added per level owned
  std::vector<int> prices;  // price of each level, in order (also sets the max level)
};

struct CosmeticDef {
  std::string id;
  std::string name;
  int price = 0;
  SDL_Color tint{255, 255, 255, 255};
};

// Relics, shop upgrades and cosmetics, loaded from items.json (UI order = file order).
class ItemDatabase {
public:
  // A missing file leaves the database empty (the shop has nothing to sell);
  // a malformed one throws std::runtime_error naming the file and the problem.
  static ItemDatabase load(const std::filesystem::path& file);

  const std::vector<RelicDef>& relics() const { return relics_; }
  const std::vector<MapPieceDef>& mapPieces() const { return mapPieces_; }
  const std::vector<UpgradeDef>& upgrades() const { return upgrades_; }
  const std::vector<CosmeticDef>& cosmetics() const { return cosmetics_; }
  const RelicDef* relic(const std::string& id) const;        // nullptr if unknown
  const MapPieceDef* mapPiece(const std::string& id) const;  // nullptr if unknown
  const CosmeticDef* cosmetic(const std::string& id) const;  // nullptr if unknown

private:
  std::vector<RelicDef> relics_;
  std::vector<MapPieceDef> mapPieces_;
  std::vector<UpgradeDef> upgrades_;
  std::vector<CosmeticDef> cosmetics_;
};

}  // namespace pp