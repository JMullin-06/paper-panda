#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <algorithm>

namespace pp {

// Small world-space bar, drawn with its bottom-center at `bottomCenter`.
// Used by enemies and training dummies.
inline void drawHealthBar(Renderer& r, const Camera& cam, SDL_FPoint bottomCenter, float fraction,
                          float width = 28.f) {
    constexpr float kHeight = 4.f;
    const float x = bottomCenter.x - width * 0.5f;
    const float y = bottomCenter.y - kHeight;
    r.fillRect({x - 1.f, y - 1.f, width + 2.f, kHeight + 2.f}, {30, 20, 15, 230}, cam);
    r.fillRect({x, y, width, kHeight}, {90, 40, 40, 255}, cam);
    r.fillRect({x, y, width * std::clamp(fraction, 0.f, 1.f), kHeight}, {210, 70, 50, 255}, cam);
}

} // namespace pp