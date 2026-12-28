#include "hub/TopDownWalker.hpp"

#include <algorithm>
#include <cmath>

namespace pp::hub {

void TopDownWalker::update(float dt, int x, int y, const Blocked& blocked) {
    moving_ = x != 0 || y != 0;
    if (!moving_) {
        walkTime_ = 0.f;
        return;
    }
    if (x != 0) {
        facing_ = Facing::Side;
        flipped_ = x < 0;
    } else {
        facing_ = y < 0 ? Facing::Up : Facing::Down;
        flipped_ = false;
    }

    const float length = std::sqrt(static_cast<float>(x * x + y * y)); // diagonals aren't faster
    const float step = kSpeed * dt / length;
    const SDL_FPoint before = feet_;
    slide(static_cast<float>(x) * step, 0.f, blocked);
    slide(0.f, static_cast<float>(y) * step, blocked);
    moving_ = before.x != feet_.x || before.y != feet_.y; // no walking on the spot at a wall
    walkTime_ = moving_ ? walkTime_ + dt : 0.f;
}

// Moves in steps of at most a pixel, so it stops flush and never jumps through anything.
void TopDownWalker::slide(float dx, float dy, const Blocked& blocked) {
    float left = std::fabs(dx + dy);
    while (left > 0.f) {
        const float step = std::min(1.f, left);
        const SDL_FPoint next{feet_.x + (dx > 0.f   ? step
                                         : dx < 0.f ? -step
                                                    : 0.f),
                              feet_.y + (dy > 0.f   ? step
                                         : dy < 0.f ? -step
                                                    : 0.f)};
        if (blocked(footprint(next)))
            return;
        feet_ = next;
        left -= step;
    }
}

int TopDownWalker::frame() const {
    const int row = facing_ == Facing::Down ? 0 : facing_ == Facing::Up ? 3 : 6;
    return row + (moving_ ? 1 + static_cast<int>(walkTime_ * 8.f) % 2 : 0);
}

} // namespace pp::hub
