#include "hub/HubSession.hpp"

#include "world/TiledMap.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>

namespace pp::hub {

namespace {

// assets/sprites/hub_landmarks.png: one frame per landmark, in this order, standing on the
// bottom edge and centred. Written by tools/make_sample_content.py.
constexpr int kArtW = 208, kArtH = 128;
constexpr const char* kArtNames[] = {"colosseum", "shop", "ancient", "boat", "monument"};

int artFrame(const std::string& name) {
    for (int i = 0; i < static_cast<int>(std::size(kArtNames)); ++i)
        if (name == kArtNames[i])
            return i;
    return static_cast<int>(std::size(kArtNames)) - 1;
}

} // namespace

HubSession::HubSession(Renderer& renderer, const std::filesystem::path& mapFile)
    : level_(physics_, renderer, mapFile), walker_(level_.spawnFeet()),
      art_(renderer.loadSpriteSheet(
          (mapFile.parent_path().parent_path() / "sprites" / "hub_landmarks.png").string(), kArtW,
          kArtH)) {
    for (const TiledObject* o : level_.objectsOfType("Landmark"))
        landmarks_.push_back({o->name, o->bounds});
    std::sort(landmarks_.begin(), landmarks_.end(), [](const Landmark& a, const Landmark& b) {
        return a.footprint.y + a.footprint.h < b.footprint.y + b.footprint.h;
    });
    if (blocked(TopDownWalker::footprint(walker_.feet())))
        throw std::runtime_error(mapFile.string() + ": the HUB spawn is inside something solid");
    for (const Place place : kPlaces) {
        const auto at = destination(mapName(place));
        if (!at)
            throw std::runtime_error(mapFile.string() + ": no destination for " + mapName(place));
        places_.push_back({place, *at});
    }
}

bool HubSession::blocked(const SDL_FRect& rect) const {
    if (rect.y + rect.h > level_.heightPx() || level_.overlapsSolid(rect))
        return true; // a top-down map has no open bottom edge
    return std::any_of(landmarks_.begin(), landmarks_.end(), [&](const Landmark& l) {
        return SDL_HasRectIntersectionFloat(&rect, &l.footprint);
    });
}

void HubSession::update(const InputManager& in, float dt) {
    const auto held = [&](Action move, Action arrow) { return in.down(move) || in.down(arrow); };
    const int x = static_cast<int>(held(Action::MoveRight, Action::AttackRight)) -
                  static_cast<int>(held(Action::MoveLeft, Action::AttackLeft));
    const int y = static_cast<int>(held(Action::MoveDown, Action::AttackDown)) -
                  static_cast<int>(held(Action::MoveUp, Action::AttackUp));
    walker_.update(dt, x, y, [this](const SDL_FRect& r) { return blocked(r); });
    level_.update(dt);
    time_ += dt;
}

void HubSession::render(Renderer& r, const Camera& cam, const SpriteSheet& walker) const {
    level_.render(r, cam);
    const SDL_FPoint feet = walker_.feet();
    const auto landmark = [&](const Landmark& l) {
        const float cx = l.footprint.x + l.footprint.w * 0.5f;
        const float base = l.footprint.y + l.footprint.h;
        // The boat rides the water.
        const float bob = l.name == "boat" ? std::round(std::sin(time_ * 2.f) * 1.5f) : 0.f;
        r.drawSprite(art_, artFrame(l.name), cx - kArtW * 0.5f, base - kArtH + bob, false, cam);
        if (l.name == "ancient") { // the rune breathes
            const auto alpha = static_cast<Uint8>(60.f + 50.f * std::sin(time_ * 2.5f));
            r.fillRect({cx - 7.f, base - 58.f, 14.f, 22.f}, {190, 150, 255, alpha}, cam);
        }
    };
    // Whatever stands further up the screen than the panda is drawn behind it.
    for (const Landmark& l : landmarks_)
        if (l.footprint.y + l.footprint.h <= feet.y)
            landmark(l);
    r.fillRect({feet.x - 10.f, feet.y - 4.f, 20.f, 5.f}, {0, 0, 0, 70}, cam); // shadow
    r.drawSprite(walker, walker_.frame(), feet.x - 16.f, feet.y - 30.f, walker_.flipped(), cam);
    for (const Landmark& l : landmarks_)
        if (l.footprint.y + l.footprint.h > feet.y)
            landmark(l);
    // Bamboo leaves drifting across the island.
    for (int i = 0; i < 24; ++i) {
        const float x = std::fmod(static_cast<float>(i) * 197.f + time_ * 14.f, widthPx());
        const float y = std::fmod(static_cast<float>(i) * 131.f + time_ * 9.f, heightPx());
        const float sway = std::sin(time_ * 2.f + static_cast<float>(i)) * 5.f;
        r.fillRect({x + sway, y, 5.f, 2.f}, {168, 196, 110, 190}, cam);
    }
}

std::optional<Place> HubSession::placeInReach() const {
    return hub::placeInReach(walker_.feet(), places_);
}

std::optional<SDL_FPoint> HubSession::destination(std::string_view name) const {
    for (const TiledObject* o : level_.objectsOfType("Destination"))
        if (o->name == name)
            return SDL_FPoint{o->bounds.x, o->bounds.y};
    return std::nullopt;
}

} // namespace pp::hub
