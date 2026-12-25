#include "render/CombatFx.hpp"

#include <algorithm>
#include <cmath>

namespace pp::fx {

namespace {
constexpr int kArcPoints = 14;

void dot(Renderer& r, const Camera& cam, SDL_FPoint p, float size, SDL_Color color) {
    r.fillRect({p.x - size * 0.5f, p.y - size * 0.5f, size, size}, color, cam);
}
} // namespace

std::vector<SDL_FPoint> slashArc(const StrikeArea& a, int sweep, float progress) {
    const float shown = std::clamp(progress * 3.f, 0.f, 1.f); // the swing itself is quick
    const int count = std::max(2, static_cast<int>(std::ceil(shown * kArcPoints)));
    // Widest angle that keeps a circle of radius `to` inside the strike's sides.
    const float half = std::asin(std::min(1.f, a.halfWidth / std::max(a.to, 1.f)));
    const float side = sweep < 0 ? -1.f : 1.f;

    std::vector<SDL_FPoint> points;
    points.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / (kArcPoints - 1);
        const float angle = side * half * (2.f * t - 1.f);
        const float radius = a.to - 4.f;
        points.push_back(a.at(radius * std::cos(angle), radius * std::sin(angle)));
    }
    return points;
}

void drawSlash(Renderer& r, const Camera& cam, const StrikeArea& area, int sweep, float progress,
               bool finisher) {
    const auto points = slashArc(area, sweep, progress);
    const Uint8 alpha = static_cast<Uint8>(std::clamp((1.f - progress) * 320.f, 0.f, 255.f));
    SDL_Color edge = kEdge;
    SDL_Color core = finisher ? kFinisher : kBlade;
    edge.a = core.a = alpha;
    const float width = finisher ? 10.f : 8.f;

    // A tapered blade: thin at the tail, thick at the leading end. Edge first, then the core.
    for (const bool inner : {false, true}) {
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            const float t = static_cast<float>(i + 1) / static_cast<float>(points.size());
            const float size = 2.f + width * t + (inner ? 0.f : 3.f);
            for (int step = 0; step < 4; ++step) {
                const float s = static_cast<float>(step) / 4.f;
                dot(r, cam,
                    {points[i].x + (points[i + 1].x - points[i].x) * s,
                     points[i].y + (points[i + 1].y - points[i].y) * s},
                    size, inner ? core : edge);
            }
        }
    }
}

SDL_FPoint hitDirection(SDL_FPoint k) {
    const float length = std::sqrt(k.x * k.x + k.y * k.y);
    if (length == 0.f)
        return {1.f, 0.f};
    return {k.x / length, k.y / length};
}

void drawImpact(Renderer& r, const Camera& cam, const Impact& impact) {
    const float t = std::clamp(impact.time / Impact::kDuration, 0.f, 1.f);
    const float length = 10.f + 16.f * t;
    const SDL_FPoint d = impact.dir;
    for (const bool inner : {false, true}) {
        const float size = (inner ? 4.f : 7.f) * (1.f - 0.6f * t);
        const SDL_Color color = inner ? kBlade : kEdge;
        // A long streak along the hit and a short one across it.
        for (float s = -1.f; s <= 1.f; s += 0.125f) {
            dot(r, cam, {impact.pos.x + d.x * s * length, impact.pos.y + d.y * s * length}, size,
                color);
            dot(r, cam,
                {impact.pos.x - d.y * s * length * 0.4f, impact.pos.y + d.x * s * length * 0.4f},
                size, color);
        }
    }
}

void drawCatchRing(Renderer& r, const Camera& cam, SDL_FPoint center, float progress) {
    const float t = std::clamp(progress, 0.f, 1.f);
    const float half = 30.f - 18.f * t;
    SDL_Color edge = kEdge, ring = kTrailBack;
    edge.a = ring.a = static_cast<Uint8>((1.f - t) * 255.f);
    const auto box = [&](float h) {
        return SDL_FRect{center.x - h, center.y - h, 2.f * h, 2.f * h};
    };
    r.strokeRect(box(half + 1.f), edge, cam);
    r.strokeRect(box(half), ring, cam);
    r.strokeRect(box(half - 1.f), ring, cam);
}

} // namespace pp::fx
