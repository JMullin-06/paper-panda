#pragma once
#include <SDL3/SDL.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace pp {

// Tiled custom properties (bool / number / string; other types are ignored).
using PropertyValue = std::variant<bool, double, std::string>;

class Properties {
  public:
    void set(std::string name, PropertyValue value) {
        map_[std::move(name)] = std::move(value);
    }

    bool getBool(const std::string& name, bool fallback = false) const {
        const auto it = map_.find(name);
        if (it == map_.end())
            return fallback;
        const bool* v = std::get_if<bool>(&it->second);
        return v ? *v : fallback;
    }
    double getNumber(const std::string& name, double fallback = 0.0) const {
        const auto it = map_.find(name);
        if (it == map_.end())
            return fallback;
        const double* v = std::get_if<double>(&it->second);
        return v ? *v : fallback;
    }
    std::string getString(const std::string& name, const std::string& fallback = {}) const {
        const auto it = map_.find(name);
        if (it == map_.end())
            return fallback;
        const std::string* v = std::get_if<std::string>(&it->second);
        return v ? *v : fallback;
    }

  private:
    std::unordered_map<std::string, PropertyValue> map_;
};

// A Tiled tile animation: which tile shows when. endsMs are cumulative end times.
struct TiledTileAnimation {
    int tileId = -1;           // local tile id this animation replaces
    std::vector<int> frames;   // local tile ids, in order
    std::vector<float> endsMs; // cumulative end time of each frame
};

struct TiledTilesetRef {
    int firstGid = 1;
    int tileWidth = 0;
    int tileHeight = 0;
    int columns = 0;
    int tileCount = 0;
    std::string imagePath; // normalized; usable directly with the renderer
    std::vector<TiledTileAnimation> animations;
};

struct TiledTileLayer {
    std::string name;
    int width = 0;
    int height = 0;
    bool visible = true;
    Properties properties;
    std::vector<std::uint32_t> gids; // width*height, row-major, flip flags stripped (0 = empty)
};

struct TiledObject {
    int id = 0;
    std::string name;
    std::string type;   // Tiled "Class"
    SDL_FRect bounds{}; // pixels, map origin top-left; w/h are 0 for points
    bool isPoint = false;
    Properties properties;
};

// Plain-data view of a Tiled JSON map. No SDL rendering or physics here, so it
// can be loaded and tested without a window.
struct TiledMap {
    int width = 0; // in tiles
    int height = 0;
    int tileWidth = 0;
    int tileHeight = 0;
    std::vector<TiledTilesetRef> tilesets;  // sorted by firstGid
    std::vector<TiledTileLayer> tileLayers; // in draw order
    std::vector<TiledObject> objects;       // from every object layer
    Properties properties;

    // Throws std::runtime_error with the file name and a readable reason.
    static TiledMap load(const std::filesystem::path& file);
};

} // namespace pp