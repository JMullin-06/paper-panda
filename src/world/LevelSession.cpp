#include "world/LevelSession.hpp"

namespace pp {

namespace {
constexpr float kKillMargin = 96.f;  // fall this far below the level to respawn
}

LevelSession::LevelSession(Renderer& renderer, const std::filesystem::path& mapFile,
                           const PlayerConfig& config, const Abilities& abilities)
    : physics_(PhysicsWorld::kDefaultGravity),
      level_(physics_, renderer, mapFile),
      player_(physics_, config, level_.spawnFeet()) {
  player_.abilities() = abilities;
}

LevelSession::Event LevelSession::update(const InputManager& input, float dt) {
  player_.update(input, dt);
  physics_.step(dt);
  player_.postStep();

  if (player_.feet().y > level_.heightPx() + kKillMargin) {
    player_.teleportToFeet(level_.spawnFeet());
    return Event::Respawned;
  }
  if (const auto& exit = level_.exitRect()) {
    const SDL_FRect body = player_.bounds();
    if (SDL_HasRectIntersectionFloat(&body, &*exit)) return Event::ReachedExit;
  }
  return Event::None;
}

}  // namespace pp