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

// Which accent the gate(s) with this id use: ids are numbered in the order they first appear.
std::size_t linkIndex(const std::vector<std::string>& gateIds, const std::string& id);

void drawSpikes(Renderer& r, const Camera& cam, const SDL_FRect& area);
// A barred iron gate that retracts upward as `open` goes 0 -> 1.
void drawGate(Renderer& r, const Camera& cam, const SDL_FRect& gate, float open, SDL_Color accent);
// A handle on a wall plate: leans left until hit, then right.
void drawLever(Renderer& r, const Camera& cam, const SDL_FRect& rect, bool on, float flash,
               float clock, SDL_Color accent);

} // namespace pp::props
