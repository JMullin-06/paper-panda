#pragma once
// Code-drawn enemy art. Each look is a list of rectangles laid out for an enemy facing right,
// mirrored when it faces left, with a dark outline around the whole silhouette. The hitbox is
// still width x height above the feet; horns, wings and bows may poke slightly past it.
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <optional>
#include <string_view>

namespace pp {

enum class EnemyLook { Beetle, Boar, Archer, Bat, IronBeetle };
std::optional<EnemyLook> parseEnemyLook(std::string_view name);

struct EnemyPose {
    SDL_FPoint feet{};
    float width = 24.f;
    float height = 24.f;
    int facing = 1;
    float time = 0.f;                  // drives legs, wings and breathing
    bool moving = false;               // legs walk only while it does
    SDL_Color color{};                 // the body color from enemies.json
    std::optional<SDL_Color> override; // hit flash or attack warning: tints every part
    bool shieldFlash = false;
};

void drawEnemy(Renderer& r, const Camera& cam, EnemyLook look, const EnemyPose& pose);

} // namespace pp
