#include "world/TiledMap.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr std::uint32_t kGidMask = 0x1FFFFFFFu; // top 3 bits are flip flags (ignored for now)

[[noreturn]] void bad(const fs::path& file, const std::string& why) {
    throw std::runtime_error(file.string() + ": " + why);
}

json readJson(const fs::path& file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Cannot open '" + file.string() + "'");
    try {
        return json::parse(in);
    } catch (const json::parse_error& e) {
        throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
    }
}

Properties readProperties(const json& node) {
    Properties props;
    if (!node.contains("properties") || !node["properties"].is_array())
        return props;
    for (const json& p : node["properties"]) {
        if (!p.contains("name") || !p.contains("value"))
            continue;
        const std::string name = p["name"].get<std::string>();
        const json& v = p["value"];
        if (v.is_boolean())
            props.set(name, v.get<bool>());
        else if (v.is_number())
            props.set(name, v.get<double>());
        else if (v.is_string())
            props.set(name, v.get<std::string>());
    }
    return props;
}

TiledTilesetRef readTileset(const fs::path& mapFile, const json& ref) {
    TiledTilesetRef ts;
    ts.firstGid = ref.value("firstgid", 1);

    json external;
    const json* def = &ref;
    fs::path baseDir = mapFile.parent_path();
    if (ref.contains("source")) {
        const fs::path tsFile =
            (mapFile.parent_path() / ref["source"].get<std::string>()).lexically_normal();
        external = readJson(tsFile);
        def = &external;
        baseDir = tsFile.parent_path();
    }

    if (!def->contains("image")) {
        bad(mapFile, "only single-image tilesets are supported (no image-collection tilesets)");
    }
    if (def->value("margin", 0) != 0 || def->value("spacing", 0) != 0) {
        bad(mapFile, "tilesets with margin or spacing are not supported yet");
    }
    ts.tileWidth = def->value("tilewidth", 0);
    ts.tileHeight = def->value("tileheight", 0);
    ts.columns = def->value("columns", 0);
    ts.tileCount = def->value("tilecount", 0);
    if (ts.tileWidth <= 0 || ts.tileHeight <= 0 || ts.columns <= 0 || ts.tileCount <= 0) {
        bad(mapFile, "tileset has invalid tile size, column count or tile count");
    }
    ts.imagePath =
        (baseDir / (*def)["image"].get<std::string>()).lexically_normal().generic_string();
    if (def->contains("tiles")) {
        for (const json& t : (*def)["tiles"]) {
            if (!t.contains("animation"))
                continue;
            TiledTileAnimation a;
            a.tileId = t.value("id", -1);
            float total = 0.f;
            for (const json& f : t["animation"]) {
                total += std::max(1.f, f.value("duration", 100.f));
                a.frames.push_back(f.value("tileid", 0));
                a.endsMs.push_back(total);
            }
            if (a.tileId >= 0 && !a.frames.empty())
                ts.animations.push_back(std::move(a));
        }
    }
    return ts;
}

TiledTileLayer readTileLayer(const fs::path& file, const json& l) {
    TiledTileLayer layer;
    layer.name = l.value("name", "");
    layer.width = l.value("width", 0);
    layer.height = l.value("height", 0);
    layer.visible = l.value("visible", true);
    layer.properties = readProperties(l);

    if (!l.contains("data") || !l["data"].is_array()) {
        bad(file, "tile layer '" + layer.name +
                      "' must use CSV encoding (Tiled: Map Properties > Tile Layer Format = CSV)");
    }
    const json& data = l["data"];
    if (data.size() !=
        static_cast<std::size_t>(layer.width) * static_cast<std::size_t>(layer.height)) {
        bad(file, "tile layer '" + layer.name + "' data size does not match its width x height");
    }
    layer.gids.reserve(data.size());
    for (const json& g : data)
        layer.gids.push_back(g.get<std::uint32_t>() & kGidMask);
    return layer;
}

void readObjects(const json& group, std::vector<TiledObject>& out) {
    if (!group.contains("objects"))
        return;
    for (const json& o : group["objects"]) {
        TiledObject obj;
        obj.id = o.value("id", 0);
        obj.name = o.value("name", "");
        // Tiled >= 1.9 writes "class"; older versions wrote "type".
        obj.type = o.value("class", o.value("type", ""));
        obj.bounds = {o.value("x", 0.f), o.value("y", 0.f), o.value("width", 0.f),
                      o.value("height", 0.f)};
        obj.isPoint = o.value("point", false);
        obj.properties = readProperties(o);
        out.push_back(std::move(obj));
    }
}

} // namespace

TiledMap TiledMap::load(const fs::path& file) {
    const json root = readJson(file);
    try {
        if (root.value("orientation", "") != "orthogonal") {
            bad(file, "only orthogonal maps are supported");
        }
        if (root.value("infinite", false)) {
            bad(file, "infinite maps are not supported (uncheck 'Infinite' in Map Properties)");
        }

        TiledMap map;
        map.width = root.value("width", 0);
        map.height = root.value("height", 0);
        map.tileWidth = root.value("tilewidth", 0);
        map.tileHeight = root.value("tileheight", 0);
        if (map.width <= 0 || map.height <= 0 || map.tileWidth <= 0 || map.tileHeight <= 0) {
            bad(file, "invalid map or tile dimensions");
        }
        map.properties = readProperties(root);

        if (root.contains("tilesets")) {
            for (const json& t : root["tilesets"])
                map.tilesets.push_back(readTileset(file, t));
        }
        std::sort(map.tilesets.begin(), map.tilesets.end(),
                  [](const TiledTilesetRef& a, const TiledTilesetRef& b) {
                      return a.firstGid < b.firstGid;
                  });

        if (!root.contains("layers") || !root["layers"].is_array())
            bad(file, "map has no layers");
        for (const json& l : root["layers"]) {
            const std::string type = l.value("type", "");
            if (type == "tilelayer") {
                TiledTileLayer layer = readTileLayer(file, l);
                if (layer.width != map.width || layer.height != map.height) {
                    bad(file, "tile layer '" + layer.name + "' size differs from the map size");
                }
                map.tileLayers.push_back(std::move(layer));
            } else if (type == "objectgroup") {
                readObjects(l, map.objects);
            } else {
                std::fprintf(stderr, "%s: ignoring unsupported layer type '%s'\n",
                             file.string().c_str(), type.c_str());
            }
        }
        return map;
    } catch (const json::exception& e) {
        throw std::runtime_error(file.string() + ": malformed map data: " + e.what());
    }
}

} // namespace pp