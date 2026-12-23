#include "gameplay/MapPiecePickup.hpp"

#include "world/Level.hpp"

#include <algorithm>
#include <cmath>

namespace pp {

void drawMapPieceIcon(Renderer& r, const Camera& cam, SDL_FPoint c, float time) {
    const float pulse = 0.5f + 0.5f * std::sin(time * 5.f);
    r.fillRect({c.x - 17.f, c.y - 15.f, 34.f, 30.f},
               {255, 225, 120, static_cast<Uint8>(40.f + pulse * 70.f)}, cam);
    r.fillRect({c.x - 12.f, c.y - 10.f, 24.f, 20.f}, {120, 90, 55, 255}, cam);  // edge
    r.fillRect({c.x - 10.f, c.y - 8.f, 20.f, 16.f}, {238, 220, 175, 255}, cam); // parchment
    for (int i = 0; i < 4; ++i) {                                               // the route
        const float fi = static_cast<float>(i);
        r.fillRect({c.x - 8.f + fi * 4.f, c.y + 3.f - fi * 3.f, 2.f, 2.f}, {150, 60, 45, 255}, cam);
    }
    r.fillRect({c.x + 6.f, c.y - 6.f, 3.f, 3.f}, {190, 50, 40, 255}, cam);
}

void MapPiecePickup::update(float dt, const Level& level) {
    time_ += dt;
    vy_ = std::min(vy_ + 900.f * dt, 500.f);
    const float next = feet_.y + vy_ * dt;
    if (vy_ > 0.f && level.overlapsSolid({feet_.x - 10.f, next - 20.f, 20.f, 20.f})) {
        feet_.y = std::floor(next / level.tileH()) * level.tileH(); // rest on top of the tile
        vy_ = 0.f;
    } else {
        feet_.y = next;
    }
}

void MapPiecePickup::render(Renderer& r, const Camera& cam) const {
    const float bob = vy_ == 0.f ? std::sin(time_ * 3.f) * 3.f - 3.f : 0.f;
    drawMapPieceIcon(r, cam, {feet_.x, feet_.y - 15.f + bob}, time_);
}

} // namespace pp
