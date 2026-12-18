#pragma once

namespace pp {

// Permanently unlockable abilities. Stage 13 serializes this to the save file.
struct Abilities {
  bool doubleJump = false;
  bool sword = false;
  bool boomerang = false;
};

}  // namespace pp