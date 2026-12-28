#include "hub/Interaction.hpp"

#include <algorithm>
#include <cmath>

namespace pp::hub {

const char* mapName(Place place) {
    switch (place) {
    case Place::Colosseum: return "colosseum";
    case Place::Shop: return "shop";
    case Place::Ancient: return "ancient";
    case Place::Boat: return "boat";
    }
    return "";
}

const char* actionText(Place place) {
    switch (place) {
    case Place::Colosseum: return "approach the Colosseum";
    case Place::Shop: return "enter the Item Shop";
    case Place::Ancient: return "consult the Ancient Shrine";
    case Place::Boat: return "board the boat";
    }
    return "";
}

float gapTo(SDL_FPoint feet, const SDL_FRect& footprint) {
    const SDL_FRect body = TopDownWalker::footprint(feet);
    const float dx =
        std::max({footprint.x - (body.x + body.w), body.x - (footprint.x + footprint.w), 0.f});
    const float dy =
        std::max({footprint.y - (body.y + body.h), body.y - (footprint.y + footprint.h), 0.f});
    return std::hypot(dx, dy);
}

std::optional<Place> placeInReach(SDL_FPoint feet, std::span<const PlaceArea> areas) {
    std::optional<Place> best;
    float bestGap = kReach;
    for (const PlaceArea& a : areas) {
        const float gap = gapTo(feet, a.footprint);
        if (gap <= bestGap) {
            best = a.place;
            bestGap = gap;
        }
    }
    return best;
}

} // namespace pp::hub
