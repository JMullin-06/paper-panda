#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace pp {

constexpr int kLevelsPerWorld = 12;

struct WorldDef {
    std::string id;
    std::string name;
    int levelCount = kLevelsPerWorld;
    std::string levelPattern; // contains the token "{NN}" for the 2-digit level number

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