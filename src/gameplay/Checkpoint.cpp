#include "gameplay/Checkpoint.hpp"

#include <cmath>

namespace pp {

void Checkpoint::render(Renderer& r, const Camera& cam) const {
    const float x = feet_.x;
    const float y = feet_.y;

    if (pulse_ > 0.f) {
        const Uint8 a = static_cast<Uint8>(pulse_ / 0.6f * 90.f);
        r.fillRect({x - 18.f, y - 58.f, 36.f, 58.f}, {255, 220, 110, a}, cam);
    }
    r.fillRect({x - 7.f, y - 4.f, 14.f, 4.f}, {85, 70, 60, 255}, cam);   // base
    r.fillRect({x - 2.f, y - 46.f, 4.f, 44.f}, {110, 80, 55, 255}, cam); // pole

    if (active_) {
        // Waving gold flag: five strips that taper and sway.
        for (int i = 0; i < 5; ++i) {
            const float fi = static_cast<float>(i);
            const float sway = std::sin(time_ * 6.f + fi * 0.8f) * 1.5f;
            r.fillRect({x + 2.f + sway, y - 46.f + fi * 4.f, 15.f - fi * 2.f, 4.f},
                       {245, 200, 70, 255}, cam);
        }
    } else {
        r.fillRect({x + 2.f, y - 46.f, 8.f, 10.f}, {130, 125, 120, 255}, cam); // limp gray flag
    }
}

} // namespace pp