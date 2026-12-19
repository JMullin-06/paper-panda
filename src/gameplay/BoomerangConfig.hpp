#pragma once
#include <SDL3/SDL.h>
#include <filesystem>

namespace pp {

// Boomerang tuning (weapons.json, "boomerang"). Times in seconds, distances in pixels.
struct BoomerangConfig {
  int damage = 8;
  SDL_FPoint knockback{170.f, -90.f};  // {forward, vertical}; forward follows the flight direction
  float throwSpeed = 420.f;            // initial speed
  float outTime = 0.9f;                // seconds outbound before turning (speed reaches 0 here)
  float curveAccel = 100.f;            // sideways acceleration that bends the outbound path
  float returnAccel = 1600.f;          // homing acceleration on the way back
  float returnMaxSpeed = 460.f;
  float catchRadius = 16.f;
  float hitSize = 14.f;                // square hitbox side
  float cooldown = 0.25f;              // after being caught, before the next throw
  float throwAnimTime = 0.2f;          // how long the throw pose plays

  // Throws std::runtime_error naming the file and the problem.
  static BoomerangConfig load(const std::filesystem::path& file);
};

}  // namespace pp