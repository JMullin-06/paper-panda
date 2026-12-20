#pragma once
#include "gameplay/BoomerangConfig.hpp"
#include "gameplay/PlayerConfig.hpp"
#include "gameplay/SwordConfig.hpp"
#include "render/AnimationSet.hpp"

namespace pp {

// Everything data-driven about the player. Owned by Game, shared (by const
// reference) with every LevelSession, so it must outlive them.
struct PlayerData {
    PlayerConfig movement;
    SwordConfig sword;
    BoomerangConfig boomerang;
    AnimationSet animations;
};

} // namespace pp