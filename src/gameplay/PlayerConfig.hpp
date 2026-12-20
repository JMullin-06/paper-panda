#pragma once

namespace pp {

// All movement tuning in pixels / seconds. Plain data so it can be loaded from
// JSON later without touching the controller.
// NOTE: jump numbers assume world gravity = 1800 px/s^2.
struct PlayerConfig {
    // Collision capsule: total height = 2 * (halfSegment + radius) = 28 px.
    float bodyRadius = 10.f;
    float bodyHalfSegment = 4.f;

    // Horizontal
    float runSpeed = 150.f;
    float sprintSpeed = 240.f;
    float groundAccel = 1400.f;
    float groundDecel = 1800.f;
    float airAccel = 1000.f;
    float airDecel = 600.f;

    // Vertical
    float jumpSpeed = 600.f;       // apex ~100 px
    float doubleJumpSpeed = 520.f; // apex ~75 px
    float jumpCutSpeed = 360.f;    // upward speed clamp on early release (~36 px hop)
    float maxFallSpeed = 700.f;
    float fallGravityScale = 1.4f; // snappier descent

    // Forgiveness
    float coyoteTime = 0.10f;
    float jumpBufferTime = 0.10f;
    int maxAirJumps = 1;

    // Health and damage
    int maxHealth = 5;
    float invulnTime = 1.0f;        // after taking a hit
    float respawnInvulnTime = 1.5f; // after respawning
    float hurtStunTime = 0.30f;     // no control while knocked back
    float stunDecel = 450.f;        // horizontal slowdown during the stun
    float hurtKnockbackX = 240.f;   // px/s away from the source
    float hurtKnockbackY = -300.f;  // px/s (negative = up)
};

} // namespace pp