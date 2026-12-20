#pragma once
#include <string_view>

namespace pp {

// Permanently unlockable abilities. Stage 13 serializes this to the save file.
struct Abilities {
    bool doubleJump = false;
    bool sword = false;
    bool boomerang = false;

    // String ids are what Tiled maps and the save file use.
    static bool isKnown(std::string_view id) {
        return id == "doubleJump" || id == "sword" || id == "boomerang";
    }

    bool has(std::string_view id) const {
        if (id == "doubleJump")
            return doubleJump;
        if (id == "sword")
            return sword;
        if (id == "boomerang")
            return boomerang;
        return false;
    }

    // Returns true only if the ability was locked and is now unlocked.
    bool unlock(std::string_view id) {
        bool* slot = nullptr;
        if (id == "doubleJump")
            slot = &doubleJump;
        else if (id == "sword")
            slot = &sword;
        else if (id == "boomerang")
            slot = &boomerang;
        if (!slot || *slot)
            return false;
        *slot = true;
        return true;
    }
};

} // namespace pp