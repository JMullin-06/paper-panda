#pragma once
// What can be used on the HUB, and which of those places the panda is standing next to.
#include "hub/TopDownWalker.hpp"

#include <SDL3/SDL.h>

#include <optional>
#include <span>

namespace pp::hub {

enum class Place { Colosseum, Shop, Ancient, Boat };

inline constexpr Place kPlaces[] = {Place::Colosseum, Place::Shop, Place::Ancient, Place::Boat};
// How wide (px) the gap between the panda and a place's footprint may be to use it. The same
// on every side, so a place can be used from anywhere around it.
inline constexpr float kReach = 24.f;

struct PlaceArea {
    Place place;
    SDL_FRect footprint; // the landmark's solid rectangle
};

// The name of the place's "Landmark" object in the HUB map.
const char* mapName(Place place);
// What the on-screen prompt offers, e.g. "enter the Item Shop".
const char* actionText(Place place);
// Distance (px) from the panda standing at `feet` to `footprint`; 0 when touching.
float gapTo(SDL_FPoint feet, const SDL_FRect& footprint);
// The closest place within reach of `feet`, if any.
std::optional<Place> placeInReach(SDL_FPoint feet, std::span<const PlaceArea> areas);

} // namespace pp::hub
