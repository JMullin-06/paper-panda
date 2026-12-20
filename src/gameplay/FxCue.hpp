#pragma once
#include <SDL3/SDL.h>

namespace pp {

// A visual effect the player asks for (dust and bounces). LevelSession turns
// these into particles, so Player stays free of rendering code.
struct FxCue {
  enum class Type { Jump, Land, Run, WallSlide, WallJump, Pogo };
  Type type;
  SDL_FPoint pos;  // world position (feet, or the wall contact point)
  float dir;       // -1 / +1: which way the effect should drift (0 = none)
  float strength;  // 0..1
};

}  // namespace pp