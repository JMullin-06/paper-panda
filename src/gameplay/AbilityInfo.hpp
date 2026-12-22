#pragma once
#include <array>
#include <string_view>

namespace pp {

// Text for the discovery panel (and the ability screen in Stage 14).
// The tutorial lines name the DEFAULT bindings; Stage 14 will generate them
// from the player's actual bindings.
struct AbilityInfo {
    std::string_view id;
    std::string_view name;
    std::array<std::string_view, 3> tutorial;
};

inline const AbilityInfo* findAbilityInfo(std::string_view id) {
    static constexpr AbilityInfo kInfo[] = {
        {"sword",
         "SWORD",
         {"Left click to swing. Chain up to 3 hits.",
          "Hold W to strike up, or S in midair to strike down.",
          "Try it on the training dummies."}},
        {"doubleJump",
         "JUMP BOOTS",
         {"Press Space again in midair to jump a second time.",
          "Push into a wall to slide down it, and jump to kick off.",
          "Reach ledges that were too high before."}},
        {"boomerang",
         "BOOMERANG",
         {"Right click to throw it. It curves back to you.",
          "It hurts enemies on the way out and on the way back.",
          "You can't throw again until it returns."}},
    };
    for (const AbilityInfo& info : kInfo) {
        if (info.id == id)
            return &info;
    }
    return nullptr;
}

} // namespace pp