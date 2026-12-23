#include "input/AttackInput.hpp"

#include <cmath>

namespace pp {

SDL_FPoint Aim::direction() const {
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float length = std::sqrt(fx * fx + fy * fy);
    if (length == 0.f)
        return {0.f, 0.f};
    return {fx / length, fy / length};
}

namespace {
// -1, 0 or +1 for one axis. `last` remembers which side was pressed most recently.
int resolve(bool negative, bool positive, int last) {
    if (negative && positive)
        return last;
    return (positive ? 1 : 0) - (negative ? 1 : 0);
}
} // namespace

void AttackInput::update(const InputManager& in) {
    const bool left = in.pressed(Action::AttackLeft), right = in.pressed(Action::AttackRight);
    const bool up = in.pressed(Action::AttackUp), down = in.pressed(Action::AttackDown);
    if (left != right)
        lastX_ = right ? 1 : -1;
    if (up != down)
        lastY_ = down ? 1 : -1;

    pressed_ = {resolve(left, right, lastX_), resolve(up, down, lastY_)};
    held_ = {resolve(in.down(Action::AttackLeft), in.down(Action::AttackRight), lastX_),
             resolve(in.down(Action::AttackUp), in.down(Action::AttackDown), lastY_)};
}

} // namespace pp
