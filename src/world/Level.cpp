#include "world/Level.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace pp {

Level::Level(PhysicsWorld& world, Renderer& renderer, const std::filesystem::path& mapFile)
    : map_(TiledMap::load(mapFile)) {
    for (const TiledTilesetRef& ref : map_.tilesets) {
        Tileset ts;
        ts.firstGid = ref.firstGid;
        ts.tileCount = ref.tileCount;
        ts.sheet = renderer.loadSpriteSheet(ref.imagePath, ref.tileWidth, ref.tileHeight);
        for (const TiledTileAnimation& a : ref.animations)
            ts.anims[a.tileId] = a;
        tilesets_.push_back(std::move(ts));
    }
    readObjects(mapFile);
    buildSolidGrid();
    buildColliders(world);
}

bool Level::overlapsSolid(const SDL_FRect& r) const {
    const float tw = static_cast<float>(map_.tileWidth);
    const float th = static_cast<float>(map_.tileHeight);
    const int c0 = static_cast<int>(std::floor(r.x / tw));
    const int c1 =
        static_cast<int>(std::ceil((r.x + r.w) / tw)) - 1; // touching an edge is not overlap
    const int r0 = static_cast<int>(std::floor(r.y / th));
    const int r1 = static_cast<int>(std::ceil((r.y + r.h) / th)) - 1;
    for (int row = r0; row <= r1; ++row) {
        for (int col = c0; col <= c1; ++col) {
            if (col < 0 || col >= map_.width || row < 0)
                return true;
            if (row >= map_.height)
                continue;
            if (solid_[static_cast<std::size_t>(row * map_.width + col)] != 0)
                return true;
        }
    }
    for (const Blocker& b : blockers_) {
        if (!b.open && SDL_HasRectIntersectionFloat(&r, &b.rect))
            return true;
    }
    return false;
}

int Level::addBlocker(PhysicsWorld& world, const SDL_FRect& rect) {
    constexpr float kPpm = PhysicsWorld::kPixelsPerMeter;
    b2BodyDef bd = b2DefaultBodyDef(); // static
    bd.position = {(rect.x + rect.w * 0.5f) / kPpm, (rect.y + rect.h * 0.5f) / kPpm};
    const b2BodyId body = b2CreateBody(world.id(), &bd);
    const b2Polygon box = b2MakeBox(rect.w * 0.5f / kPpm, rect.h * 0.5f / kPpm);
    const b2ShapeDef sd = makeShapeDef(0.f);
    b2CreatePolygonShape(body, &sd, &box);
    blockers_.push_back(Blocker{rect, body, false});
    return static_cast<int>(blockers_.size()) - 1;
}

void Level::setBlockerOpen(int id, bool open) {
    Blocker& b = blockers_.at(static_cast<std::size_t>(id));
    if (b.open == open)
        return;
    b.open = open;
    if (open)
        b2Body_Disable(b.body);
    else
        b2Body_Enable(b.body);
}

std::vector<const TiledObject*> Level::objectsOfType(std::string_view type) const {
    std::vector<const TiledObject*> out;
    for (const TiledObject& o : map_.objects) {
        if (o.type == type)
            out.push_back(&o);
    }
    return out;
}

void Level::readObjects(const std::filesystem::path& mapFile) {
    bool foundSpawn = false;
    for (const TiledObject& o : map_.objects) {
        if (o.type == "PlayerSpawn") {
            // Point: feet position. Rectangle: bottom-center.
            spawnFeet_ = o.isPoint
                             ? SDL_FPoint{o.bounds.x, o.bounds.y}
                             : SDL_FPoint{o.bounds.x + o.bounds.w * 0.5f, o.bounds.y + o.bounds.h};
            foundSpawn = true;
        } else if (o.type == "LevelExit") {
            if (!o.isPoint && o.bounds.w > 0.f && o.bounds.h > 0.f) {
                exit_ = o.bounds;
            } else {
                std::fprintf(stderr, "%s: LevelExit must be a rectangle; ignoring\n",
                             mapFile.string().c_str());
            }
        }
    }
    if (!foundSpawn) {
        throw std::runtime_error(mapFile.string() + ": map has no object with class 'PlayerSpawn'");
    }
    if (!exit_) {
        std::fprintf(stderr, "%s: warning: map has no 'LevelExit'; it cannot be completed\n",
                     mapFile.string().c_str());
    }
}

void Level::buildSolidGrid() {
    solid_.assign(static_cast<std::size_t>(map_.width) * static_cast<std::size_t>(map_.height), 0);
    for (const TiledTileLayer& layer : map_.tileLayers) {
        if (!layer.properties.getBool("solid"))
            continue;
        for (std::size_t i = 0; i < layer.gids.size(); ++i) {
            if (layer.gids[i] != 0)
                solid_[i] = 1;
        }
    }
}

bool Level::solid(int col, int row) const {
    // Outside the map counts as empty, so levels should be enclosed by solid tiles.
    if (col < 0 || row < 0 || col >= map_.width || row >= map_.height)
        return false;
    return solid_[static_cast<std::size_t>(row * map_.width + col)] != 0;
}

void Level::buildColliders(PhysicsWorld& world) const {
    constexpr float kPpm = PhysicsWorld::kPixelsPerMeter;
    const int w = map_.width, h = map_.height;
    const float tw = static_cast<float>(map_.tileWidth);
    const float th = static_cast<float>(map_.tileHeight);

    std::vector<char> used(static_cast<std::size_t>(w * h), 0);
    auto isUsed = [&](int c, int r) { return used[static_cast<std::size_t>(r * w + c)] != 0; };

    for (int r = 0; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            if (!solid(c, r) || isUsed(c, r))
                continue;

            // Grow right, then grow down while the whole row segment is free solid.
            int c2 = c;
            while (c2 + 1 < w && solid(c2 + 1, r) && !isUsed(c2 + 1, r))
                ++c2;
            int r2 = r;
            auto rowFree = [&](int rr) {
                for (int x = c; x <= c2; ++x) {
                    if (!solid(x, rr) || isUsed(x, rr))
                        return false;
                }
                return true;
            };
            while (r2 + 1 < h && rowFree(r2 + 1))
                ++r2;

            for (int y = r; y <= r2; ++y) {
                for (int x = c; x <= c2; ++x)
                    used[static_cast<std::size_t>(y * w + x)] = 1;
            }

            const float wPx = static_cast<float>(c2 - c + 1) * tw;
            const float hPx = static_cast<float>(r2 - r + 1) * th;
            const float cx = static_cast<float>(c) * tw + wPx * 0.5f;
            const float cy = static_cast<float>(r) * th + hPx * 0.5f;

            b2BodyDef bd = b2DefaultBodyDef(); // static by default
            bd.position = {cx / kPpm, cy / kPpm};
            const b2BodyId body = b2CreateBody(world.id(), &bd);
            const b2Polygon box = b2MakeBox(wPx * 0.5f / kPpm, hPx * 0.5f / kPpm);
            const b2ShapeDef sd = makeShapeDef(0.f);
            b2CreatePolygonShape(body, &sd, &box);
        }
    }
}

auto Level::tilesetFor(std::uint32_t gid) const -> const Tileset* {
    const int g = static_cast<int>(gid);
    // tilesets_ is sorted by firstGid, so the last one starting at or below g owns it.
    for (auto it = tilesets_.rbegin(); it != tilesets_.rend(); ++it) {
        if (g >= it->firstGid)
            return (g < it->firstGid + it->tileCount) ? &*it : nullptr;
    }
    return nullptr;
}

int Level::animatedTile(const Tileset& ts, int localId) const {
    const auto it = ts.anims.find(localId);
    if (it == ts.anims.end())
        return localId;
    const TiledTileAnimation& a = it->second;
    const float total = a.endsMs.back();
    const float t = static_cast<float>(std::fmod(animTimeMs_, static_cast<double>(total)));
    for (std::size_t i = 0; i < a.endsMs.size(); ++i) {
        if (t < a.endsMs[i])
            return a.frames[i];
    }
    return a.frames.back();
}

void Level::setTint(Renderer& r, SDL_Color tint) {
    tint_ = tint;
    for (Tileset& ts : tilesets_)
        r.setSpriteTint(ts.sheet, tint);
}

void Level::render(Renderer& r, const Camera& cam) const {
    const float tw = static_cast<float>(map_.tileWidth);
    const float th = static_cast<float>(map_.tileHeight);
    const int c0 = std::max(0, static_cast<int>(std::floor(cam.x() / tw)) - 1);
    const int c1 =
        std::min(map_.width - 1, static_cast<int>(std::floor((cam.x() + cam.viewW()) / tw)) + 1);
    const int r0 = std::max(0, static_cast<int>(std::floor(cam.y() / th)) - 1);
    const int r1 =
        std::min(map_.height - 1, static_cast<int>(std::floor((cam.y() + cam.viewH()) / th)) + 1);

    for (const TiledTileLayer& layer : map_.tileLayers) {
        if (!layer.visible)
            continue;
        for (int row = r0; row <= r1; ++row) {
            for (int col = c0; col <= c1; ++col) {
                const std::uint32_t gid =
                    layer.gids[static_cast<std::size_t>(row * map_.width + col)];
                if (gid == 0)
                    continue;
                const Tileset* ts = tilesetFor(gid);
                if (!ts)
                    continue;
                // Tiled aligns oversized tiles to the bottom-left of their cell.
                const float x = static_cast<float>(col) * tw;
                const float y =
                    static_cast<float>(row + 1) * th - static_cast<float>(ts->sheet.frameH);
                const int local = static_cast<int>(gid) - ts->firstGid;
                r.drawSprite(ts->sheet, animatedTile(*ts, local), x, y, false, cam);
            }
        }
    }

    if (exit_) { // placeholder door
        const SDL_FRect& e = *exit_;
        const SDL_Color frame =
            exitActive_ ? SDL_Color{150, 100, 40, 255} : SDL_Color{80, 75, 80, 255};
        const SDL_Color inner =
            exitActive_ ? SDL_Color{230, 190, 70, 255} : SDL_Color{50, 48, 55, 255};
        r.fillRect(e, frame, cam);
        r.fillRect({e.x + 4.f, e.y + 4.f, e.w - 8.f, e.h - 4.f}, inner, cam);
    }
}

} // namespace pp