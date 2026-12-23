#pragma once
// Builds throwaway test levels: a shipped level's terrain plus whatever objects a test adds,
// so tests do not depend on the (changing) object layout of the real levels.
#include "TestSupport.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace pp::test {

inline nlohmann::json tiledObject(int id, const std::string& type, double x, double y, double w = 0,
                                  double h = 0, const nlohmann::json& props = nlohmann::json::object()) {
    nlohmann::json o = {{"id", id}, {"name", type + std::to_string(id)}, {"type", type}, {"x", x}, {"y", y},
                        {"width", w}, {"height", h}, {"rotation", 0}, {"visible", true}};
    if (w == 0 && h == 0) o["point"] = true;
    nlohmann::json list = nlohmann::json::array();
    for (auto it = props.begin(); it != props.end(); ++it) {
        const char* type = it->is_boolean() ? "bool" : it->is_number_integer() ? "int"
                           : it->is_number() ? "float" : "string";
        list.push_back({{"name", it.key()}, {"type", type}, {"value", *it}});
    }
    if (!list.empty()) o["properties"] = list;
    return o;
}

// A block of solid tiles (inclusive tile coordinates) to add to the level's solid layer.
struct SolidBox {
    int col0, row0, col1, row1;
};

// `baseAsset` is a level path under assets/ (e.g. "levels/bamboo_forest/level_03.tmj").
// Existing objects are dropped except those whose class is in `keep`; `extra` objects are added.
inline std::filesystem::path derivedLevel(const TempDir& dir, const std::string& baseAsset,
                                          const std::vector<nlohmann::json>& extra,
                                          const std::set<std::string>& keep = {"PlayerSpawn", "LevelExit"},
                                          const std::vector<SolidBox>& solids = {}) {
    std::ifstream in(assetPath(baseAsset));
    nlohmann::json map = nlohmann::json::parse(in);
    for (nlohmann::json& ts : map["tilesets"])  // tileset paths were relative to the original folder
        if (ts.contains("source")) ts["source"] = assetPath("tilesets/placeholder.tsj").string();
    bool added = false;
    for (nlohmann::json& layer : map["layers"]) {
        if (layer["type"] == "tilelayer" && !solids.empty()) {
            // Reuse a solid tile id already present in this layer (the first non-empty one).
            auto& data = layer["data"];
            int gid = 0;
            for (const auto& v : data)
                if (v.get<int>() != 0) { gid = v.get<int>(); break; }
            const int w = map["width"].get<int>();
            for (const SolidBox& b : solids)
                for (int r = b.row0; r <= b.row1; ++r)
                    for (int c = b.col0; c <= b.col1; ++c) data[static_cast<std::size_t>(r * w + c)] = gid;
            continue;
        }
        if (layer["type"] != "objectgroup") continue;
        nlohmann::json kept = nlohmann::json::array();
        for (const nlohmann::json& o : layer["objects"]) {
            const std::string t = o.contains("type") ? o["type"].get<std::string>() : o.value("class", "");
            if (keep.count(t)) kept.push_back(o);
        }
        if (!added) {
            for (const nlohmann::json& o : extra) kept.push_back(o);
            added = true;
        }
        layer["objects"] = kept;
    }
    return dir.write("derived_level.tmj", map.dump());
}

}  // namespace pp::test
