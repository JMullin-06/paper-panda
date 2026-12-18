#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

namespace pp {

// Smooth-follow camera clamped to the level bounds so it never shows
// anything outside the world.
class Camera {
public:
  Camera(float viewW, float viewH) : viewW_(viewW), viewH_(viewH) {}

  void setBounds(float worldW, float worldH) {
    worldW_ = worldW;
    worldH_ = worldH;
    clamp();
  }

  // Jump instantly (level start, respawn).
  void snapTo(float cx, float cy) {
    x_ = cx - viewW_ * 0.5f;
    y_ = cy - viewH_ * 0.5f;
    clamp();
  }

  // Frame-rate independent exponential smoothing toward the target center.
  void follow(float cx, float cy, float dt) {
    const float t = 1.0f - std::exp(-kFollowSpeed * dt);
    x_ += (cx - viewW_ * 0.5f - x_) * t;
    y_ += (cy - viewH_ * 0.5f - y_) * t;
    clamp();
  }

  float x() const { return x_; }
  float y() const { return y_; }
  float viewW() const { return viewW_; }
  float viewH() const { return viewH_; }
  
  // Pixel-snapped world -> screen conversion.
  SDL_FPoint toScreen(float wx, float wy) const {
    return {std::floor(wx - x_), std::floor(wy - y_)};
  }

private:
  static constexpr float kFollowSpeed = 8.0f;

  void clamp() {
    x_ = std::clamp(x_, 0.0f, std::max(0.0f, worldW_ - viewW_));
    y_ = std::clamp(y_, 0.0f, std::max(0.0f, worldH_ - viewH_));
  }

  float viewW_, viewH_;
  float worldW_ = 0.f, worldH_ = 0.f;
  float x_ = 0.f, y_ = 0.f;
};

}  // namespace pp