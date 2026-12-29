#include "world/WorldDatabase.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

namespace {
constexpr const char* kLevelToken = "{NN}";
}

std::string WorldDef::levelPath(int levelNumber) const {
    char digits[16];
    std::snprintf(digits, sizeof digits, "%02d", levelNumber);
    std::string path = levelPattern;
    const std::size_t pos = path.find(kLevelToken); // presence validated in load()
    path.replace(pos, std::strlen(kLevelToken), digits);
    return path;
}

WorldDatabase WorldDatabase::load(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Cannot open '" + file.string() + "'");

    json root;
    try {
        root = json::parse(in);
    } catch (const json::parse_error& e) {
        throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
    }

    WorldDatabase db;
    try {
        if (!root.contains("worlds") || !root["worlds"].is_array()) {
            throw std::runtime_error(file.string() + ": missing 'worlds' array");
        }
        for (const json& w : root["worlds"]) {
            WorldDef def;
            def.id = w.value("id", "");
            def.name = w.value("name", "");
            def.levelCount = w.value("levelCount", kLevelsPerWorld);
            def.levelPattern = w.value("levelPattern", "");
            def.mapPiece = w.value("mapPiece", "");
            def.startsCharted = w.value("startsCharted", false);
            if (def.id.empty() || def.levelPattern.find(kLevelToken) == std::string::npos) {
                throw std::runtime_error(
                    file.string() + ": each world needs an 'id' and a 'levelPattern' containing " +
                    kLevelToken);
            }
            if (def.levelCount != kLevelsPerWorld) {
                std::fprintf(stderr, "%s: world '%s' has %d levels (design calls for %d)\n",
                             file.string().c_str(), def.id.c_str(), def.levelCount,
                             kLevelsPerWorld);
            }
            // "map": { "cell": [col, row] }. Without it, islands ring the HUB clockwise from the
            // west, where its port is. ("theme" beside it is read by tools/make_map_art.py.)
            static constexpr int kRing[8][2] = {{0, 1}, {0, 0}, {1, 0}, {2, 0},
                                                {2, 1}, {2, 2}, {1, 2}, {0, 2}};
            const std::size_t n = db.worlds_.size() % 8;
            def.mapCol = kRing[n][0];
            def.mapRow = kRing[n][1];
            if (w.contains("map")) {
                const json& cell = w.at("map").at("cell");
                def.mapCol = cell.at(0).get<int>();
                def.mapRow = cell.at(1).get<int>();
                const bool inGrid =
                    def.mapCol >= 0 && def.mapCol <= 2 && def.mapRow >= 0 && def.mapRow <= 2;
                if (!inGrid || (def.mapCol == 1 && def.mapRow == 1)) {
                    throw std::runtime_error(file.string() + ": world '" + def.id +
                                             "' needs a map cell around the HUB");
                }
            }
            db.worlds_.push_back(std::move(def));
        }
    } catch (const json::exception& e) {
        throw std::runtime_error(file.string() + ": malformed data: " + e.what());
    }

    if (db.worlds_.empty())
        throw std::runtime_error(file.string() + ": no worlds defined");
    return db;
}

} // namespace pp