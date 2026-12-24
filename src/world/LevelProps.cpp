#include "world/LevelProps.hpp"

#include <algorithm>
#include <cmath>

namespace pp::props {

std::size_t linkIndex(const std::vector<std::string>& gateIds, const std::string& id) {
    std::vector<std::string> seen;
    for (const std::string& g : gateIds) {
        if (g == id)
            break;
        if (std::find(seen.begin(), seen.end(), g) == seen.end())
            seen.push_back(g);
    }
    return seen.size() % kLinkColors.size();
}

void drawSpikes(Renderer& r, const Camera& cam, const SDL_FRect& h) {
    const float q = h.h * 0.25f;
    r.fillRect({h.x, h.y + 3.f * q, h.w, q}, kSpikeEdge, cam);
    for (float x = h.x; x + 8.f <= h.x + h.w + 0.01f; x += 8.f) {
        // A dark outline one step wider than each tier, so the points read on any backdrop.
        r.fillRect({x, h.y + 2.f * q, 8.f, q}, kSpikeEdge, cam);
        r.fillRect({x + 1.f, h.y + q, 6.f, q}, kSpikeEdge, cam);
        r.fillRect({x + 2.f, h.y, 4.f, q}, kSpikeEdge, cam);
        r.fillRect({x + 1.f, h.y + 2.f * q, 6.f, q}, kSpikeBody, cam);
        r.fillRect({x + 2.f, h.y + q, 4.f, q}, kSpikeBody, cam);
        r.fillRect({x + 3.f, h.y + 1.f, 2.f, q - 1.f}, kSpikeTip, cam);
    }
}

void drawGate(Renderer& r, const Camera& cam, const SDL_FRect& g, float open, SDL_Color accent) {
    const float h = g.h * (1.f - open);
    if (h <= 0.5f)
        return;
    r.fillRect({g.x, g.y, g.w, h}, kIron, cam);
    for (float x = g.x + 6.f; x + 4.f < g.x + g.w; x += 10.f)
        r.fillRect({x, g.y, 4.f, h}, kIronBar, cam);
    // Bands in the lever's color, spaced from the bottom edge so they ride up with the gate.
    for (float y = g.y + h - 12.f; y > g.y; y -= 48.f)
        r.fillRect({g.x, y, g.w, 6.f}, accent, cam);
}

void drawLever(Renderer& r, const Camera& cam, const SDL_FRect& rc, bool on, float flash,
               float clock, SDL_Color accent) {
    const float cx = rc.x + rc.w * 0.5f;
    const float base = rc.y + rc.h;
    r.fillRect({cx - 11.f, base - 10.f, 22.f, 10.f}, kIron, cam);
    r.fillRect({cx - 11.f, base - 10.f, 22.f, 2.f}, accent, cam);

    // The handle, stepped from the pivot out to the knob.
    const float side = on ? 1.f : -1.f;
    const float length = std::max(12.f, rc.h - 18.f);
    constexpr int kSteps = 6;
    // Dark outline first, then a light core so the handle still shows against a dusk sky.
    for (const bool core : {false, true}) {
        const float half = core ? 2.f : 4.f;
        for (int i = 0; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps;
            r.fillRect({cx + side * 9.f * t - half, base - 10.f - length * t, 2.f * half, 6.f},
                       core ? kHandle : kIron, cam);
        }
    }
    const float kx = cx + side * 9.f;
    const float ky = base - 10.f - length;
    const SDL_Color knob = flash > 0.f ? SDL_Color{255, 255, 255, 255} : accent;
    r.fillRect({kx - 8.f, ky - 8.f, 16.f, 16.f}, kIron, cam);
    r.fillRect({kx - 6.f, ky - 6.f, 12.f, 12.f}, knob, cam);

    if (!on) { // a pulsing ring says "hit me"
        const float pulse = 0.5f + 0.5f * std::sin(clock * 6.f);
        const float grow = 2.f + 2.f * pulse;
        SDL_Color ring = accent;
        ring.a = static_cast<Uint8>(90.f + 150.f * pulse);
        r.strokeRect({kx - 8.f - grow, ky - 8.f - grow, 16.f + 2.f * grow, 16.f + 2.f * grow}, ring,
                     cam);
    }
}

SDL_FPoint LinkPulse::at(float t) const {
    t = std::clamp(t, 0.f, 1.f);
    return {from.x + (to.x - from.x) * t,
            from.y + (to.y - from.y) * t - 40.f * 4.f * t * (1.f - t)};
}

void drawPulse(Renderer& r, const Camera& cam, const LinkPulse& pulse) {
    const float head = pulse.time / LinkPulse::kDuration;
    for (int i = 5; i >= 0; --i) { // tail first, so the head is on top
        const float t = head - 0.06f * static_cast<float>(i);
        if (t < 0.f)
            continue;
        const SDL_FPoint p = pulse.at(t);
        const float size = 12.f - 1.5f * static_cast<float>(i);
        r.fillRect({p.x - size * 0.5f - 1.f, p.y - size * 0.5f - 1.f, size + 2.f, size + 2.f},
                   kIron, cam);
        r.fillRect({p.x - size * 0.5f, p.y - size * 0.5f, size, size}, pulse.color, cam);
    }
}

void drawExit(Renderer& r, const Camera& cam, const SDL_FRect& e, bool open, float clock) {
    // Posts and an overhanging double roof beam: a shape nothing else in the level has.
    r.fillRect({e.x, e.y, e.w, e.h}, kIron, cam);
    const SDL_FRect door{e.x + 10.f, e.y + 20.f, e.w - 20.f, e.h - 20.f};
    if (open) {
        const float glow = 0.5f + 0.5f * std::sin(clock * 3.f);
        r.fillRect(door, {255, static_cast<Uint8>(214.f + 30.f * glow), 140, 255}, cam);
        // Arrows drifting upward: "this way".
        const float shift = std::fmod(clock * 18.f, 22.f);
        for (float y = door.y + door.h - 12.f - shift; y >= door.y + 4.f; y -= 22.f) {
            const float cx = door.x + door.w * 0.5f;
            for (int i = 0; i < 4; ++i) {
                const float step = static_cast<float>(i) * 4.f;
                r.fillRect({cx - step - 4.f, y + step, 4.f, 4.f}, kWood, cam);
                r.fillRect({cx + step, y + step, 4.f, 4.f}, kWood, cam);
            }
        }
    } else {
        for (float y = door.y + 10.f; y < door.y + door.h - 6.f; y += 22.f)
            r.fillRect({door.x, y, door.w, 8.f}, kSpikeBody, cam);
    }
    for (const float x : {e.x + 2.f, e.x + e.w - 10.f})
        r.fillRect({x, e.y + 14.f, 8.f, e.h - 14.f}, kWood, cam);
    r.fillRect({e.x - 10.f, e.y - 4.f, e.w + 20.f, 12.f}, kIron, cam);
    r.fillRect({e.x - 8.f, e.y - 2.f, e.w + 16.f, 8.f}, open ? kGold : kWood, cam);
    r.fillRect({e.x - 2.f, e.y + 12.f, e.w + 4.f, 6.f}, kWood, cam);
}

void drawBossDoor(Renderer& r, const Camera& cam, const SDL_FRect& seal, float clock) {
    const float top = seal.y + seal.h - 128.f; // measured from the floor, so it stays on screen
    const float x = seal.x - 16.f;
    const float w = seal.w + 32.f;
    r.fillRect({x, top, w, 10.f}, kIron, cam);
    for (int i = 0; i < 3; ++i) {
        const float px = x + 4.f + static_cast<float>(i) * (w - 8.f) / 3.f;
        const float sway = std::sin(clock * 3.f + static_cast<float>(i)) * 1.5f;
        r.fillRect({px - 1.f + sway, top + 10.f, 16.f, 26.f}, kIron, cam);
        r.fillRect({px + 1.f + sway, top + 10.f, 12.f, 24.f}, kSpikeBody, cam);
    }
}

} // namespace pp::props
