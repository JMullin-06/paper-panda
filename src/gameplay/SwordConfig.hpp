#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <string>
#include <vector>

namespace pp {

// One swing of the combo. Times in seconds, distances in pixels.
struct SwordStep {
    std::string animation;
    int damage = 1;
    SDL_FPoint knockback{200.f, -100.f}; // forward swings: {forward, vertical}
    float windup = 0.05f;                // no hitbox yet
    float active = 0.08f;                // hitbox is live
    float recovery = 0.12f;              // committed to the swing
    float reach = 32.f;                  // hitbox length in the strike direction
    float arc = 28.f;                    // hitbox thickness
    float lunge = 0.f;                   // forward speed kick on grounded forward swings

    float duration() const {
        return windup + active + recovery;
    }
};

struct SwordConfig {
    std::vector<SwordStep> steps;
    float comboWindow = 0.30f;     // time after a step ends in which a press continues the combo
    float cooldown = 0.35f;        // delay after the final step before a new combo can begin
    float groundMoveScale = 0.25f; // top-speed multiplier while swinging on the ground
    float attackDecel = 500.f;     // ground deceleration while swinging (px/s^2)
    float slashFade = 0.08f;       // slash visual lingers this long after the active window

    // Throws std::runtime_error naming the file and the problem.
    static SwordConfig load(const std::filesystem::path& file);
};

} // namespace pp