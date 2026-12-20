#include "physics/PhysicsWorld.hpp"

#include <stdexcept>

namespace pp {

PhysicsWorld::PhysicsWorld(float gravityPxPerSec2) {
    b2WorldDef def = b2DefaultWorldDef();
    // The game's y axis points down, so positive y gravity pulls things down.
    def.gravity = {0.f, gravityPxPerSec2 / kPixelsPerMeter};
    world_ = b2CreateWorld(&def);
    if (!b2World_IsValid(world_)) {
        throw std::runtime_error("b2CreateWorld failed");
    }
}

PhysicsWorld::~PhysicsWorld() {
    if (b2World_IsValid(world_))
        b2DestroyWorld(world_);
}

void PhysicsWorld::step(float dt) {
    b2World_Step(world_, dt, kSubSteps);
}

} // namespace pp