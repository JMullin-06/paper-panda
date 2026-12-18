#pragma once
#include "core/Camera.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Renderer.hpp"
#include <SDL3/SDL.h>
#include <string>
#include <vector>

namespace pp {

// Hard-coded test layout. Stage 5 replaces this with Tiled (TMX/JSON) loading.
std::vector<std::string> testLevelRows();

// Tile grid: '#' = solid, 'P' = player spawn, anything else = empty.
// Solid tiles become static Box2D rectangles (greedily merged).
class Level {
public:
  static constexpr int kTileSize = 32;

  Level(PhysicsWorld& world, std::vector<std::string> rows);

  float widthPx() const { return static_cast<float>(width_ * kTileSize); }
  float heightPx() const { return static_cast<float>(height_ * kTileSize); }
  SDL_FPoint spawnFeet() const { return spawnFeet_; }

  void render(Renderer& r, const Camera& cam) const;

private:
  bool solid(int col, int row) const;
  void buildColliders(PhysicsWorld& world) const;

  std::vector<std::string> rows_;
  int width_ = 0;
  int height_ = 0;
  SDL_FPoint spawnFeet_{48.f, 48.f};
};

}  // namespace pp