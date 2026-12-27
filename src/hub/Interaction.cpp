#include "hub/Interaction.hpp"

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

std::optional<Place> placeInReach(SDL_FPoint feet, std::span<const PlacePoint> points) {
    std::optional<Place> best;
    float bestDistance = kReach;
    for (const PlacePoint& p : points) {
        const float d = std::hypot(p.at.x - feet.x, p.at.y - feet.y);
        if (d <= bestDistance) {
            best = p.place;
            bestDistance = d;
        }
    }
    return best;
}

} // namespace pp::hub
