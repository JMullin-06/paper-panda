#pragma once

namespace pp {

// A run of consecutive frames in a sprite sheet.
struct Animation {
    int firstFrame = 0;
    int frameCount = 1;
    float fps = 8.f;
    bool loop = true;
    bool operator==(const Animation&) const = default;
};

class Animator {
  public:
    // Switching to the animation that is already playing does not restart it.
    void play(const Animation& anim) {
        if (anim == current_)
            return;
        playFromStart(anim);
    }

    // Always restarts (used for attacks, which must replay even if identical).
    void playFromStart(const Animation& anim) {
        current_ = anim;
        time_ = 0.f;
        finished_ = false;
    }

    void update(float dt) {
        time_ += dt;
        finished_ =
            !current_.loop && time_ * current_.fps >= static_cast<float>(current_.frameCount);
    }

    int frame() const {
        int step = static_cast<int>(time_ * current_.fps);
        if (current_.loop) {
            step %= current_.frameCount;
        } else if (step >= current_.frameCount) {
            step = current_.frameCount - 1;
        }
        return current_.firstFrame + step;
    }

    bool finished() const {
        return finished_;
    }

  private:
    Animation current_{};
    float time_ = 0.f;
    bool finished_ = false;
};

} // namespace pp