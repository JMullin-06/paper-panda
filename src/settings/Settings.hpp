#pragma once
#include <algorithm>

namespace pp {

// User settings, saved with the game. The settings screen (next stage) edits this.
struct Settings {
  float masterVolume = 0.8f;
  float musicVolume = 0.8f;
  float sfxVolume = 0.8f;
  bool fullscreen = false;
  int windowWidth = 1280;
  int windowHeight = 720;
  bool vsync = true;
  bool integerScaling = false;  // false: scale to fit (letterboxed); true: whole-number scales only

  // Clamps everything to sane values (a hand-edited save can contain anything).
  void sanitize() {
    masterVolume = std::clamp(masterVolume, 0.f, 1.f);
    musicVolume = std::clamp(musicVolume, 0.f, 1.f);
    sfxVolume = std::clamp(sfxVolume, 0.f, 1.f);
    windowWidth = std::clamp(windowWidth, 640, 7680);
    windowHeight = std::clamp(windowHeight, 360, 4320);
  }
};

}  // namespace pp