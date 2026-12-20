#pragma once
#include <box2d/box2d.h>

namespace pp {

// RAII owner of a Box2D world. Anything that owns bodies must be destroyed
// BEFORE this object (declare it earlier in the owning class).
class PhysicsWorld {
  public:
    static constexpr float kPixelsPerMeter = 32.f;
    static constexpr float kDefaultGravity = 1800.f; // px/s^2, y-down
    static constexpr int kSubSteps = 4;

    explicit PhysicsWorld(float gravityPxPerSec2 = kDefaultGravity);
    ~PhysicsWorld();
    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    b2WorldId id() const {
        return world_;
    }
    void step(float dt);

  private:
    b2WorldId world_;
};

// Single place that knows how Box2D's shape definition stores friction.
// Box2D 3.1.x: material.friction.  Box2D 3.0.x: change to `sd.friction`.
inline b2ShapeDef makeShapeDef(float friction) {
    b2ShapeDef sd = b2DefaultShapeDef();
    sd.material.friction = friction;
    return sd;
}

} // namespace pp