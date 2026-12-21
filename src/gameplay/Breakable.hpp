#pragma once
#include "combat/Hit.hpp"
#include "core/Camera.hpp"
#include "render/Renderer.hpp"
#include <algorithm>
#include <cstdint>

namespace pp {

// A wall (or crate) that blocks the way until hit `hits` times by the sword or
// boomerang. It is a Level blocker while intact; LevelSession opens the blocker
// once it reports being broken.
class Breakable final : public Hurtable {
public:
  Breakable(const SDL_FRect& rect, int hits, int blocker, int objectId)
      : rect_(rect), hits_(hits), maxHits_(hits), blocker_(blocker), objectId_(objectId) {}

  void update(float dt) { shake_ = std::max(0.f, shake_ - dt); }

  // Slightly inflated: the boomerang bounces off the solid before it overlaps it.
  SDL_FRect hurtbox() const override;
  bool takeHit(const Hit& hit) override;
  bool dead() const { return broken_; }
  // Treat this attack as already applied, so it can't damage the wall.
  void ignoreAttack(std::uint32_t attackId) { lastAttackId_ = attackId; }

  // True exactly once, on the first call after it breaks.
  bool consumeBroken() {
    if (!broken_ || reported_) return false;
    reported_ = true;
    return true;
  }
  int blocker() const { return blocker_; }
  int objectId() const { return objectId_; }
  const SDL_FRect& rect() const { return rect_; }

  void render(Renderer& r, const Camera& cam) const;

private:
  SDL_FRect rect_;
  int hits_;
  int maxHits_;
  int blocker_;
  int objectId_;
  bool broken_ = false;
  bool reported_ = false;
  float shake_ = 0.f;
  std::uint32_t lastAttackId_ = 0;
};

}  // namespace pp