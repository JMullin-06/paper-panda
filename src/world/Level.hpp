#pragma once
#include "core/Camera.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Renderer.hpp"
#include "world/TiledMap.hpp"

#include <SDL3/SDL.h>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace pp {

// A loaded Tiled map: draws its tile layers, owns the static colliders
// (tile layers with the custom bool property `solid`), and exposes the
// PlayerSpawn / LevelExit objects. Must outlive nothing it doesn't own: it
// must be destroyed before the Renderer (textures) and the PhysicsWorld.
class Level {
  public:
    Level(PhysicsWorld& world, Renderer& renderer, const std::filesystem::path& mapFile);

    // Movable solid rectangles (used for gates). The rect should be tile-aligned,
    // because enemy collision snaps to tile edges. Returns an id for setBlockerOpen.
    int addBlocker(PhysicsWorld& world, const SDL_FRect& rect);
    void setBlockerOpen(int id, bool open);
    float widthPx() const {
        return static_cast<float>(map_.width * map_.tileWidth);
    }
    float heightPx() const {
        return static_cast<float>(map_.height * map_.tileHeight);
    }
    SDL_FPoint spawnFeet() const {
        return spawnFeet_;
    }
    const std::optional<SDL_FRect>& exitRect() const {
        return exit_;
    }

    // A locked exit is drawn dim and cannot be used (boss levels lock it until the boss falls).
    void setExitActive(bool active) {
        exitActive_ = active;
    }
    bool exitActive() const {
        return exitActive_;
    }

    // All map objects whose Tiled class equals `type` (valid for this Level's lifetime).
    std::vector<const TiledObject*> objectsOfType(std::string_view type) const;

    float tileW() const {
        return static_cast<float>(map_.tileWidth);
    }
    float tileH() const {
        return static_cast<float>(map_.tileHeight);
    }

    // True if the rectangle overlaps any solid tile. Outside the map counts as
    // solid on the left, right and top, and as open air below (so things can fall out).
    bool overlapsSolid(const SDL_FRect& rect) const;

    void update(float dt) {
        time_ += dt;
        animTimeMs_ += static_cast<double>(dt) * 1000.0; // animated tiles
    }
    // Palette: multiplies the tile colors (and anything the level draws to match them).
    void setTint(Renderer& r, SDL_Color tint);
    SDL_Color tint() const {
        return tint_;
    }

    void render(Renderer& r, const Camera& cam) const;

  private:
    struct Tileset {
        int firstGid = 1;
        int tileCount = 0;
        SpriteSheet sheet;
        std::unordered_map<int, TiledTileAnimation> anims; // local id -> animation
    };
    struct Blocker {
        SDL_FRect rect;
        b2BodyId body;
        bool open = false;
    };
    std::vector<Blocker> blockers_;
    auto tilesetFor(std::uint32_t gid) const -> const Tileset*;
    bool solid(int col, int row) const;
    void readObjects(const std::filesystem::path& mapFile);
    void buildSolidGrid();
    void buildColliders(PhysicsWorld& world) const;
    bool exitActive_ = true;
    float time_ = 0.f; // for the exit's animation
    int animatedTile(const Tileset& ts, int localId) const;
    double animTimeMs_ = 0.0;
    SDL_Color tint_{255, 255, 255, 255};
    TiledMap map_;
    std::vector<Tileset> tilesets_;
    std::vector<char> solid_; // width*height, merged from all `solid` layers
    SDL_FPoint spawnFeet_{};
    std::optional<SDL_FRect> exit_;
};

} // namespace pp