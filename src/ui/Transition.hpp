#pragma once
// A short fade-in after moving between places (HUB, map, level select, level). It is only
// drawn on top: input is never held back, so it cannot slow you down or trap you.
#include <algorithm>

namespace pp {

class Transition {
  public:
    static constexpr float kDuration = 0.25f; // seconds

    void start() {
        left_ = kDuration;
    }
    void update(float dt) {
        left_ = std::max(0.f, left_ - dt);
    }
    bool active() const {
        return left_ > 0.f;
    }
    // Opacity of the dark cover: 1 as it starts, 0 once finished.
    float cover() const {
        return left_ / kDuration;
    }

  private:
    float left_ = 0.f;
};

} // namespace pp
