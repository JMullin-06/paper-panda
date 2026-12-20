#include "gameplay/Coin.hpp"

#include <algorithm>
#include <cmath>

namespace pp {

void Coin::render(Renderer& r, const Camera& cam) const {
    if (collected_)
        return;
    // Bob up and down, and squash the width to fake a spin.
    const float phase = static_cast<float>(id_) * 0.7f;
    const float cx = center_.x;
    const float cy = center_.y + std::sin(time_ * 3.f + phase) * 2.f;
    const float w = std::max(2.f, 12.f * std::fabs(std::cos(time_ * 4.f + phase)));

    r.fillRect({cx - w * 0.5f - 1.f, cy - 7.f, w + 2.f, 14.f}, {120, 80, 20, 255}, cam);
    r.fillRect({cx - w * 0.5f, cy - 6.f, w, 12.f}, {250, 205, 60, 255}, cam);
    r.fillRect({cx - w * 0.25f, cy - 4.f, std::max(1.f, w * 0.3f), 7.f}, {255, 240, 150, 255}, cam);
}

} // namespace pp