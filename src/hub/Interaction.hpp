#pragma once
// What can be used on the HUB, and which of those places the panda is standing at.
#include <SDL3/SDL.h>

#include <optional>
#include <span>

namespace pp::hub {

enum class Place { Colosseum, Shop, Ancient, Boat };

inline constexpr Place kPlaces[] = {Place::Colosseum, Place::Shop, Place::Ancient, Place::Boat};
// How near (px) the panda's feet must be to a place's destination point to use it.
inline constexpr float kReach = 44.f;

struct PlacePoint {
    Place place;
    SDL_FPoint at;
};

// The name of the place's "Destination" object in the HUB map.
const char* mapName(Place place);
// What the on-screen prompt offers, e.g. "enter the Item Shop".
const char* actionText(Place place);
// The closest place within reach of `feet`, if any.
std::optional<Place> placeInReach(SDL_FPoint feet, std::span<const PlacePoint> points);

} // namespace pp::hub
