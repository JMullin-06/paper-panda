#include "gameplay/Projectile.hpp"
#include "world/Level.hpp"

namespace pp {

void Projectile::update(float dt, const Level& level) {
  life_ -= dt;
  pos_.x += vel_.x * dt;
  pos_.y += vel_.y * dt;
  if (level.overlapsSolid(rect())) life_ = 0.f;
}

void Projectile::render(Renderer& r, const Camera& cam) const {
  const SDL_FRect b = rect();
  r.fillRect({b.x - vel_.x * 0.03f, b.y - vel_.y * 0.03f, b.w, b.h}, {235, 190, 80, 90}, cam);  // trail
  r.fillRect({b.x - 1.f, b.y - 1.f, b.w + 2.f, b.h + 2.f}, {90, 60, 30, 255}, cam);
  r.fillRect(b, {235, 190, 80, 255}, cam);
  r.fillRect({b.x + b.w * 0.25f, b.y + b.h * 0.25f, b.w * 0.5f, b.h * 0.5f}, {255, 245, 190, 255}, cam);
}

}  // namespace pp