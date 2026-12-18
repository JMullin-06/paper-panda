#pragma once
#include "gameplay/Abilities.hpp"
#include "gameplay/Player.hpp"
#include "gameplay/PlayerConfig.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Renderer.hpp"
#include "world/Level.hpp"
#include <filesystem>

namespace pp {

// Everything that lives and dies with one loaded level: its physics world,
// the level geometry and the player. Replaced wholesale when changing levels.
class LevelSession {
public:
  enum class Event { None, Respawned, ReachedExit };

  LevelSession(Renderer& renderer, const std::filesystem::path& mapFile, const PlayerConfig& config,
               const Abilities& abilities);

  // One fixed step: player input -> physics -> post-step, then rule checks.
  Event update(const InputManager& input, float dt);

  Level& level() { return level_; }
  const Level& level() const { return level_; }
  Player& player() { return player_; }
  const Player& player() const { return player_; }

private:
  // Declaration order is destruction order in reverse:
  // player's body, then the level's bodies, then the physics world.
  PhysicsWorld physics_;
  Level level_;
  Player player_;
};

}  // namespace pp