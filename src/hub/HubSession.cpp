#include "hub/HubSession.hpp"

#include "world/TiledMap.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace pp::hub {

HubSession::HubSession(Renderer& renderer, const std::filesystem::path& mapFile)
    : level_(physics_, renderer, mapFile), walker_(level_.spawnFeet()) {
    // Written by tools/make_hub_art.py.
    const auto artDir = mapFile.parent_path().parent_path() / "sprites" / "hub";
    // Landmarks can be used; props (houses, lamps, fences...) only stand there.
    for (const char* type : {"Landmark", "Prop"}) {
        for (const TiledObject* o : level_.objectsOfType(type)) {
            auto found = art_.find(o->name);
            if (found == art_.end()) {
                Texture image = renderer.loadImage((artDir / (o->name + ".png")).string());
                const int w = static_cast<int>(image.width()), h = static_cast<int>(image.height());
                found = art_.emplace(o->name, SpriteSheet{std::move(image), w, h}).first;
            }
            landmarks_.push_back({o->name, o->bounds, &found->second});
        }
    }
    std::sort(landmarks_.begin(), landmarks_.end(), [](const Landmark& a, const Landmark& b) {
        return a.footprint.y + a.footprint.h < b.footprint.y + b.footprint.h;
    });
    if (blocked(TopDownWalker::footprint(walker_.feet())))
        throw std::runtime_error(mapFile.string() + ": the HUB spawn is inside something solid");
    for (const Place place : kPlaces) {
        const auto footprint = landmark(mapName(place));
        if (!footprint)
            throw std::runtime_error(mapFile.string() + ": no landmark for " + mapName(place));
        places_.push_back({place, *footprint});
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

SDL_FRect HubSession::Landmark::artRect() const {
    const float w = static_cast<float>(art->frameW), h = static_cast<float>(art->frameH);
    return {footprint.x + (footprint.w - w) * 0.5f, footprint.y + footprint.h - h, w, h};
}

Uint8 HubSession::alphaOf(const Landmark& l) const {
    const SDL_FPoint feet = walker_.feet();
    const SDL_FRect panda{feet.x - 16.f, feet.y - 30.f, 32.f, 32.f};
    const SDL_FRect picture = l.artRect();
    const bool hides =
        drawnOverPanda(feet, l.footprint) && SDL_HasRectIntersectionFloat(&panda, &picture);
    return hides ? kSeeThrough : 255;
}

void HubSession::render(Renderer& r, const Camera& cam, const SpriteSheet& walker) const {
    level_.render(r, cam);
    const SDL_FPoint feet = walker_.feet();
    const auto drawLandmark = [&](const Landmark& l) {
        const SDL_FRect at = l.artRect();
        // The boat rides the water.
        const float bob = l.name == "boat" ? std::round(std::sin(time_ * 2.f) * 1.5f) : 0.f;
        const Uint8 alpha = alphaOf(l);
        r.drawSprite(*l.art, 0, at.x, at.y + bob, false, cam, 1.f, 1.f, alpha);
        if (l.name == "ancient") { // the crystal over the altar breathes
            const float glow = 70.f + 55.f * std::sin(time_ * 2.5f);
            const SDL_Color c{214, 190, 255, static_cast<Uint8>(glow * alpha / 255.f)};
            const float cx = at.x + at.w * 0.5f, cy = at.y + at.h - 58.f; // see art_ancient
            for (int i = 0; i < 4; ++i) {                                 // a soft diamond
                const float halfW = 16.f - 4.f * static_cast<float>(i);
                const float halfH = 5.f + 5.f * static_cast<float>(i);
                r.fillRect({cx - halfW, cy - halfH, 2.f * halfW, 2.f * halfH},
                           {c.r, c.g, c.b, static_cast<Uint8>(c.a / 4)}, cam);
            }
        }
    };
    for (const Landmark& l : landmarks_)
        if (!drawnOverPanda(feet, l.footprint))
            drawLandmark(l);
    r.fillRect({feet.x - 10.f, feet.y - 4.f, 20.f, 5.f}, {0, 0, 0, 70}, cam); // shadow
    r.drawSprite(walker, walker_.frame(), feet.x - 16.f, feet.y - 30.f, walker_.flipped(), cam);
    for (const Landmark& l : landmarks_)
        if (drawnOverPanda(feet, l.footprint))
            drawLandmark(l);
}

std::optional<Place> HubSession::placeInReach() const {
    return hub::placeInReach(walker_.feet(), places_);
}

const HubSession::Landmark* HubSession::find(std::string_view name) const {
    for (const Landmark& l : landmarks_)
        if (l.name == name)
            return &l;
    return nullptr;
}

std::optional<SDL_FRect> HubSession::landmark(std::string_view name) const {
    const Landmark* l = find(name);
    return l ? std::optional{l->footprint} : std::nullopt;
}

std::optional<SDL_FRect> HubSession::artRect(std::string_view name) const {
    const Landmark* l = find(name);
    return l ? std::optional{l->artRect()} : std::nullopt;
}

std::optional<Uint8> HubSession::landmarkAlpha(std::string_view name) const {
    const Landmark* l = find(name);
    return l ? std::optional{alphaOf(*l)} : std::nullopt;
}

} // namespace pp::hub
