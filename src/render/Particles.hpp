#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <cstddef>
#include <random>
#include <vector>

namespace pp {

// Minimal square-particle system for sparks and bursts (placeholder VFX).
class ParticleSystem {
  public:
    // Flings `count` particles from `pos` in random directions at up to `speed`
    // px/s; `bias` is added to every particle's velocity. `gravity` pulls it down (negative
    // floats it upwards).
    void burst(SDL_FPoint pos, int count, SDL_Color color, float speed, float life,
               SDL_FPoint bias = {0.f, 0.f}, float gravity = kGravity);
    void update(float dt);
    void render(Renderer& r, const Camera& cam) const;
    void clear() {
        particles_.clear();
    }

  private:
    struct Particle {
        SDL_FPoint pos;
        SDL_FPoint vel;
        float life;
        float maxLife;
        float size;
        SDL_Color color;
        float gravity;
    };
    static constexpr std::size_t kMaxParticles = 512;
    static constexpr float kGravity = 500.f;

    std::vector<Particle> particles_;
    std::mt19937 rng_{1234567u};
};

} // namespace pp