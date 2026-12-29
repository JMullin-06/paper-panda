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
    // id (items.json) of the map piece that charts this island and so opens it. The boss of the
    // island before drops it. May be empty.
    std::string mapPiece;
    bool startsCharted = false;  // a new game already holds this island's piece

    // The island's piece of the adventure map: a cell of its 3x3 grid. (1, 1) is the HUB.
    int mapCol = 0, mapRow = 1;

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