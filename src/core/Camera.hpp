#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pp {

// Smooth-follow camera clamped to a bounds rectangle so it never shows
// anything outside it. The bounds can change (boss arenas): the camera eases
// into the new limits instead of jumping. Also provides pixel-snapped shake.
class Camera {
  public:
    Camera(float viewW, float viewH) : viewW_(viewW), viewH_(viewH) {}

    // Whole-level bounds, applied at once (level load).
    void setBounds(float worldW, float worldH) {
        target_ = bounds_ = {0.f, 0.f, worldW, worldH};
        clamp();
    }
    // New limits; the camera eases into them while following.
    void setBoundsRect(const SDL_FRect& r) {
        target_ = r;
    }

    // Jump instantly (level start, respawn), including to the target bounds.
    void snapTo(float cx, float cy) {
        bounds_ = target_;
        x_ = cx - viewW_ * 0.5f;
        y_ = cy - viewH_ * 0.5f;
        clamp();
    }

    // Frame-rate independent exponential smoothing toward the target center.
    void follow(float cx, float cy, float dt) {
        const float t = 1.0f - std::exp(-kFollowSpeed * dt);
        bounds_.x += (target_.x - bounds_.x) * t;
        bounds_.y += (target_.y - bounds_.y) * t;
        bounds_.w += (target_.w - bounds_.w) * t;
        bounds_.h += (target_.h - bounds_.h) * t;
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

    float x() const {
        return x_;
    }
    float y() const {
        return y_;
    }
    float viewW() const {
        return viewW_;
    }
    float viewH() const {
        return viewH_;
    }

    // Pixel-snapped world -> screen conversion (includes the shake offset).
    SDL_FPoint toScreen(float wx, float wy) const {
        return {std::floor(wx - x_) + offX_, std::floor(wy - y_) + offY_};
    }

  private:
    static constexpr float kFollowSpeed = 8.0f;

    void clamp() {
        x_ = std::clamp(x_, bounds_.x, std::max(bounds_.x, bounds_.x + bounds_.w - viewW_));
        y_ = std::clamp(y_, bounds_.y, std::max(bounds_.y, bounds_.y + bounds_.h - viewH_));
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
    SDL_FRect bounds_{0.f, 0.f, 0.f, 0.f}; // limits in force right now
    SDL_FRect target_{0.f, 0.f, 0.f, 0.f}; // limits being eased toward
    float x_ = 0.f, y_ = 0.f;
    float shakeAmp_ = 0.f, shakeDuration_ = 0.f, shakeTime_ = 0.f;
    float offX_ = 0.f, offY_ = 0.f;
    std::uint32_t rng_ = 2463534242u;
};

} // namespace pp