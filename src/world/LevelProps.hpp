#pragma once
// Drawing for the level's interactive props and hazards. Each kind has its own silhouette and
// color, and a lever wears the same accent color as the gate it opens.
#include "core/Camera.hpp"
#include "render/Renderer.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace pp::props {

// Accent colors for lever and gate pairs: amber, cyan, violet. All light, to stand out
// against the dark iron of the gate and lever plate.
inline constexpr std::array<SDL_Color, 3> kLinkColors = {
    {{255, 190, 40, 255}, {70, 215, 235, 255}, {215, 160, 255, 255}}};
inline constexpr SDL_Color kIron{42, 36, 48, 255};      // gate and lever plate
inline constexpr SDL_Color kIronBar{92, 86, 104, 255};  // highlights on the iron
inline constexpr SDL_Color kHandle{214, 208, 224, 255}; // lever handle core
inline constexpr SDL_Color kSpikeEdge{60, 10, 18, 255};
inline constexpr SDL_Color kSpikeBody{214, 48, 52, 255};
inline constexpr SDL_Color kSpikeTip{255, 236, 228, 255};

inline constexpr SDL_Color kWood{150, 92, 48, 255};    // exit posts and roof
inline constexpr SDL_Color kGold{255, 205, 70, 255};   // open exit, reached checkpoint
inline constexpr SDL_Color kCloth{132, 128, 140, 255}; // checkpoint not yet reached

// The spark that runs from a lever to its gate, so the player sees what just opened.
struct LinkPulse {
    static constexpr float kDuration = 0.6f;
    SDL_FPoint from{}, to{};
    SDL_Color color{};
    float time = 0.f;

    bool done() const {
        return time >= kDuration;
    }
    // Along a shallow arc from the lever to the gate; `t` runs 0..1.
    SDL_FPoint at(float t) const;
};

// Which accent the gate(s) with this id use: ids are numbered in the order they first appear.
std::size_t linkIndex(const std::vector<std::string>& gateIds, const std::string& id);

void drawSpikes(Renderer& r, const Camera& cam, const SDL_FRect& area);
// A barred iron gate that retracts upward as `open` goes 0 -> 1.
void drawGate(Renderer& r, const Camera& cam, const SDL_FRect& gate, float open, SDL_Color accent);
// A handle on a wall plate: leans left until hit, then right.
void drawLever(Renderer& r, const Camera& cam, const SDL_FRect& rect, bool on, float flash,
               float clock, SDL_Color accent);

void drawPulse(Renderer& r, const Camera& cam, const LinkPulse& pulse);
// A roofed gateway: glowing with rising arrows when open, dark and barred when locked.
void drawExit(Renderer& r, const Camera& cam, const SDL_FRect& rect, bool open, float clock);
// Red pennants over the doorway that seals behind you, shown until the fight starts.
void drawBossDoor(Renderer& r, const Camera& cam, const SDL_FRect& seal, float clock);

} // namespace pp::props
