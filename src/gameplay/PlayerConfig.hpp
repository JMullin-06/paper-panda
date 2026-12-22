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

    // Crouch (total height = 2 * (halfSegment + radius) = 20 px; standing is 28 px)
    float crouchRadius = 8.f;
    float crouchHalfSegment = 2.f;
    float crouchSpeedScale = 0.4f; // of run speed

    // Wall movement: needs the Jump Boots ability too (set wallMovement = false to turn both off)
    bool wallMovement = true;
    float wallSlideSpeed = 90.f;  // max fall speed while sliding
    float wallJumpSpeedX = 230.f; // kick away from the wall
    float wallJumpSpeedY = 520.f;
    float wallJumpLock = 0.16f;   // horizontal control is taken for this long
    float wallCoyoteTime = 0.10f; // can still wall-jump this long after leaving the wall

    // Down-strike bounce
    float pogoSpeed = 500.f;
};

} // namespace pp