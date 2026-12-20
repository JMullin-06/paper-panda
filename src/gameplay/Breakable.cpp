#include "gameplay/Breakable.hpp"

namespace pp {

SDL_FRect Breakable::hurtbox() const {
  if (broken_) return {0.f, 0.f, 0.f, 0.f};
  return {rect_.x - 4.f, rect_.y - 4.f, rect_.w + 8.f, rect_.h + 8.f};
}

bool Breakable::takeHit(const Hit& hit) {
  if (broken_ || hit.attackId == lastAttackId_) return false;  // once per attack
  lastAttackId_ = hit.attackId;
  if (--hits_ <= 0) broken_ = true;
  else shake_ = 0.2f;
  return true;
}

void Breakable::render(Renderer& r, const Camera& cam) const {
  if (broken_) return;
  const float jx = shake_ > 0.f ? ((static_cast<int>(shake_ * 80.f) % 2 == 0) ? 2.f : -2.f) : 0.f;
  const SDL_FRect b{rect_.x + jx, rect_.y, rect_.w, rect_.h};

  r.fillRect(b, {150, 115, 70, 255}, cam);
  for (float y = b.y + 8.f; y < b.y + b.h; y += 16.f) {  // plank seams
    r.fillRect({b.x, y, b.w, 2.f}, {105, 78, 48, 255}, cam);
  }
  r.fillRect({b.x, b.y, 3.f, b.h}, {105, 78, 48, 255}, cam);
  r.fillRect({b.x + b.w - 3.f, b.y, 3.f, b.h}, {105, 78, 48, 255}, cam);
  for (int i = 0; i < maxHits_ - hits_; ++i) {  // cracks grow with damage
    r.fillRect({b.x + 6.f + static_cast<float>(i) * 7.f, b.y + 10.f + static_cast<float>(i) * 14.f, 3.f, 12.f},
               {50, 35, 25, 255}, cam);
  }
}

}  // namespace pp