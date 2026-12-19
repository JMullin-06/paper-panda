#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pp {

// Smooth-follow camera clamped to the level bounds so it never shows
// anything outside the world. Also provides pixel-snapped screen shake.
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

  // Screen shake: amplitude in pixels, decaying linearly to zero over `duration`.
  // A weaker shake never overrides a stronger one still in progress.
  void shake(float amplitudePx, float durationSec) {
    if (amplitudePx >= currentAmplitude()) {
      shakeAmp_ = amplitudePx;
      shakeDuration_ = durationSec;
      shakeTime_ = durationSec;
    }
  }

  // Call once per rendered frame.
  void updateShake(float dt) {
    if (shakeTime_ <= 0.f) {
      offX_ = offY_ = 0.f;
      return;
    }
    shakeTime_ = std::max(0.f, shakeTime_ - dt);
    const float amp = currentAmplitude();
    offX_ = std::round(nextSigned() * amp);
    offY_ = std::round(nextSigned() * amp);
  }

  float x() const { return x_; }
  float y() const { return y_; }
  float viewW() const { return viewW_; }
  float viewH() const { return viewH_; }

  // Pixel-snapped world -> screen conversion (includes the shake offset).
  SDL_FPoint toScreen(float wx, float wy) const {
    return {std::floor(wx - x_) + offX_, std::floor(wy - y_) + offY_};
  }

private:
  static constexpr float kFollowSpeed = 8.0f;

  void clamp() {
    x_ = std::clamp(x_, 0.0f, std::max(0.0f, worldW_ - viewW_));
    y_ = std::clamp(y_, 0.0f, std::max(0.0f, worldH_ - viewH_));
  }

  float currentAmplitude() const {
    return shakeDuration_ > 0.f ? shakeAmp_ * (shakeTime_ / shakeDuration_) : 0.f;
  }

  // xorshift32: tiny deterministic RNG, returns a value in [-1, 1).
  float nextSigned() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_) / 2147483648.f - 1.f;
  }

  float viewW_, viewH_;
  float worldW_ = 0.f, worldH_ = 0.f;
  float x_ = 0.f, y_ = 0.f;
  float shakeAmp_ = 0.f, shakeDuration_ = 0.f, shakeTime_ = 0.f;
  float offX_ = 0.f, offY_ = 0.f;
  float toastTime_ = 0.f;  // "checkpoint reached" message timer
  std::uint32_t rng_ = 2463534242u;
};

}  // namespace pp