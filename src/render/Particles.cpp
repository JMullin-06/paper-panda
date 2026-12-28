#include "render/Particles.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pp {

void ParticleSystem::burst(SDL_FPoint pos, int count, SDL_Color color, float speed, float life,
                           SDL_FPoint bias, float gravity) {
    std::uniform_real_distribution<float> angle(0.f, 2.f * std::numbers::pi_v<float>);
    std::uniform_real_distribution<float> spd(0.4f * speed, speed);
    std::uniform_real_distribution<float> lifeJitter(0.6f, 1.f);
    std::uniform_real_distribution<float> size(2.f, 4.f);

    for (int i = 0; i < count && particles_.size() < kMaxParticles; ++i) {
        const float a = angle(rng_);
        const float s = spd(rng_);
        const float l = life * lifeJitter(rng_);
        particles_.push_back(Particle{pos,
                                      {std::cos(a) * s + bias.x, std::sin(a) * s + bias.y},
                                      l,
                                      l,
                                      size(rng_),
                                      color,
                                      gravity});
    }
}

void ParticleSystem::update(float dt) {
    for (Particle& p : particles_) {
        p.vel.y += p.gravity * dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.life -= dt;
    }
    std::erase_if(particles_, [](const Particle& p) { return p.life <= 0.f; });
}

void ParticleSystem::render(Renderer& r, const Camera& cam) const {
    for (const Particle& p : particles_) {
        SDL_Color c = p.color;
        c.a = static_cast<Uint8>(std::clamp(p.life / p.maxLife, 0.f, 1.f) *
                                 static_cast<float>(p.color.a));
        r.fillRect({p.pos.x - p.size * 0.5f, p.pos.y - p.size * 0.5f, p.size, p.size}, c, cam);
    }
}

} // namespace pp