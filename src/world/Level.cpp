#include "world/Level.hpp"
#include <algorithm>
#include <cmath>

namespace pp {

std::vector<std::string> testLevelRows() {
  constexpr int kW = 50, kH = 22;
  std::string empty(kW, '.');
  empty.front() = empty.back() = '#';
  std::vector<std::string> rows(kH, empty);
  rows[0] = std::string(kW, '#');

  auto fill = [&](int row, int from, int to) {
    for (int c = from; c <= to; ++c) rows[row][c] = '#';
  };

  // Stepping stones (each 2 tiles above the last: single-jump reachable).
  fill(18, 6, 10);
  fill(16, 12, 16);
  fill(14, 18, 22);
  fill(12, 24, 29);
  // 4 tiles above the last one: requires the double jump.
  fill(8, 31, 35);
  // Right side: a platform and a 2-tile-high block to test walls.
  fill(18, 38, 42);
  fill(18, 44, 45);
  fill(19, 44, 45);
  // Floor with a 4-tile pit (cols 30-33): needs a sprint jump.
  for (int r : {20, 21}) {
    fill(r, 0, 29);
    fill(r, 34, 49);
  }
  rows[19][3] = 'P';
  return rows;
}

Level::Level(PhysicsWorld& world, std::vector<std::string> rows) : rows_(std::move(rows)) {
  height_ = static_cast<int>(rows_.size());
  for (const auto& r : rows_) width_ = std::max(width_, static_cast<int>(r.size()));
  for (auto& r : rows_) r.resize(static_cast<std::size_t>(width_), '.');  // pad ragged rows

  for (int r = 0; r < height_; ++r) {
    for (int c = 0; c < width_; ++c) {
      if (rows_[r][c] == 'P') {
        spawnFeet_ = {static_cast<float>(c * kTileSize + kTileSize / 2),
                      static_cast<float>((r + 1) * kTileSize)};
      }
    }
  }
  buildColliders(world);
}

bool Level::solid(int col, int row) const {
  if (col < 0 || row < 0 || col >= width_ || row >= height_) return false;
  return rows_[row][col] == '#';
}

void Level::buildColliders(PhysicsWorld& world) const {
  constexpr float kPpm = PhysicsWorld::kPixelsPerMeter;
  std::vector<char> used(static_cast<std::size_t>(width_ * height_), 0);
  auto isUsed = [&](int c, int r) { return used[static_cast<std::size_t>(r * width_ + c)] != 0; };

  for (int r = 0; r < height_; ++r) {
    for (int c = 0; c < width_; ++c) {
      if (!solid(c, r) || isUsed(c, r)) continue;

      // Grow right, then grow down while the whole row segment is free solid.
      int c2 = c;
      while (c2 + 1 < width_ && solid(c2 + 1, r) && !isUsed(c2 + 1, r)) ++c2;
      int r2 = r;
      auto rowFree = [&](int rr) {
        for (int x = c; x <= c2; ++x) {
          if (!solid(x, rr) || isUsed(x, rr)) return false;
        }
        return true;
      };
      while (r2 + 1 < height_ && rowFree(r2 + 1)) ++r2;

      for (int y = r; y <= r2; ++y) {
        for (int x = c; x <= c2; ++x) used[static_cast<std::size_t>(y * width_ + x)] = 1;
      }

      const float wPx = static_cast<float>((c2 - c + 1) * kTileSize);
      const float hPx = static_cast<float>((r2 - r + 1) * kTileSize);
      const float cx = static_cast<float>(c * kTileSize) + wPx * 0.5f;
      const float cy = static_cast<float>(r * kTileSize) + hPx * 0.5f;

      b2BodyDef bd = b2DefaultBodyDef();  // static by default
      bd.position = {cx / kPpm, cy / kPpm};
      const b2BodyId body = b2CreateBody(world.id(), &bd);
      const b2Polygon box = b2MakeBox(wPx * 0.5f / kPpm, hPx * 0.5f / kPpm);
      const b2ShapeDef sd = makeShapeDef(0.f);
      b2CreatePolygonShape(body, &sd, &box);
    }
  }
}

void Level::render(Renderer& r, const Camera& cam) const {
  const float t = static_cast<float>(kTileSize);
  const int c0 = std::max(0, static_cast<int>(std::floor(cam.x() / t)));
  const int c1 = std::min(width_ - 1, static_cast<int>(std::floor((cam.x() + cam.viewW()) / t)));
  const int r0 = std::max(0, static_cast<int>(std::floor(cam.y() / t)));
  const int r1 = std::min(height_ - 1, static_cast<int>(std::floor((cam.y() + cam.viewH()) / t)));

  for (int row = r0; row <= r1; ++row) {
    for (int col = c0; col <= c1; ++col) {
      if (!solid(col, row)) continue;
      const float x = static_cast<float>(col) * t;
      const float y = static_cast<float>(row) * t;
      r.fillRect({x, y, t, t}, {120, 100, 80, 255}, cam);
      if (!solid(col, row - 1)) {  // lighter "grass" strip on exposed tops
        r.fillRect({x, y, t, 6.f}, {110, 150, 90, 255}, cam);
      }
    }
  }
}

}  // namespace pp