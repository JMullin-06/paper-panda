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

} // namespace pp::props
