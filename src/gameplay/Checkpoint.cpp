#include "gameplay/Checkpoint.hpp"

#include "world/LevelProps.hpp"

#include <cmath>

namespace pp {

void Checkpoint::render(Renderer& r, const Camera& cam) const {
    const float x = feet_.x;
    const float y = feet_.y;

    if (pulse_ > 0.f) {
        const Uint8 a = static_cast<Uint8>(pulse_ / 0.6f * 120.f);
        r.fillRect({x - 22.f, y - 66.f, 48.f, 66.f}, {255, 220, 110, a}, cam);
    }
    r.fillRect({x - 9.f, y - 6.f, 18.f, 6.f}, props::kIron, cam);   // base
    r.fillRect({x - 3.f, y - 56.f, 6.f, 52.f}, props::kIron, cam);  // pole
    r.fillRect({x - 1.f, y - 56.f, 2.f, 52.f}, props::kCloth, cam); // lit edge, for dusk
    r.fillRect({x - 4.f, y - 62.f, 8.f, 8.f}, props::kIron, cam);   // lamp
    r.fillRect({x - 2.f, y - 60.f, 4.f, 4.f}, active_ ? props::kGold : props::kCloth, cam);

    if (active_) {
        // Flying gold banner: dark edged strips that taper and sway.
        for (int i = 0; i < 5; ++i) {
            const float fi = static_cast<float>(i);
            const float sway = std::sin(time_ * 6.f + fi * 0.8f) * 1.5f;
            const float width = 24.f - fi * 2.f;
            r.fillRect({x + 3.f + sway, y - 53.f + fi * 5.f, width + 2.f, 6.f}, props::kIron, cam);
            r.fillRect({x + 3.f + sway, y - 52.f + fi * 5.f, width, 5.f}, props::kGold, cam);
        }
    } else { // furled: a thin roll hanging against the pole
        r.fillRect({x + 3.f, y - 52.f, 9.f, 26.f}, props::kIron, cam);
        r.fillRect({x + 3.f, y - 51.f, 7.f, 24.f}, props::kCloth, cam);
    }
}

} // namespace pp