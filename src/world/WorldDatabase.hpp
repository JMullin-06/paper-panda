#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace pp {

constexpr int kLevelsPerWorld = 5;  // levels 1-4 teach, level 5 is the boss

struct WorldDef {
    std::string id;
    std::string name;
    int levelCount = kLevelsPerWorld;
    std::string levelPattern; // contains the token "{NN}" for the 2-digit level number
    std::string mapPiece;     // id (items.json) of the map piece this world's boss drops; may be empty

    float mapX = 0.f, mapY = 0.f; // where the island sits on the adventure map (640x360)

    // 1-based level number.
    std::string levelPath(int levelNumber) const;
};

class WorldDatabase {
  public:
    // Throws std::runtime_error on missing or malformed data.
    static WorldDatabase load(const std::filesystem::path& file);

    const std::vector<WorldDef>& worlds() const {
        return worlds_;
    }

  private:
    std::vector<WorldDef> worlds_;
};

} // namespace pp