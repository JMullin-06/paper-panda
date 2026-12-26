#include "hub/HubSession.hpp"

#include "world/TiledMap.hpp"

#include <algorithm>
#include <stdexcept>

namespace pp::hub {

namespace {

constexpr SDL_Color kEdge{42, 34, 40, 255};

// A filled block with a dark outline.
void block(Renderer& r, const Camera& cam, float x, float y, float w, float h, SDL_Color c) {
    r.fillRect({x - 2.f, y - 2.f, w + 4.f, h + 4.f}, kEdge, cam);
    r.fillRect({x, y, w, h}, c, cam);
}

// Placeholder art. `f` is the solid footprint; roofs and masts rise above it.
void drawLandmark(Renderer& r, const Camera& cam, const std::string& name, const SDL_FRect& f) {
    const float x = f.x, w = f.w, base = f.y + f.h;
    if (name == "colosseum") {
        block(r, cam, x, base - 96.f, w, 96.f, {196, 168, 128, 255});
        block(r, cam, x - 6.f, base - 104.f, w + 12.f, 12.f, {170, 140, 104, 255});
        for (float a = x + 14.f; a + 22.f < x + w; a += 36.f) { // arches
            block(r, cam, a, base - 40.f, 20.f, 40.f, {74, 56, 52, 255});
            block(r, cam, a + 3.f, base - 76.f, 14.f, 20.f, {74, 56, 52, 255});
        }
    } else if (name == "shop") {
        block(r, cam, x + 4.f, base - 52.f, w - 8.f, 52.f, {176, 124, 78, 255});
        block(r, cam, x + 14.f, base - 30.f, 20.f, 30.f, {96, 62, 40, 255});
        block(r, cam, x + 46.f, base - 34.f, 36.f, 18.f, {250, 220, 130, 255});
        for (int i = 0; i < 6; ++i) // striped awning
            block(r, cam, x - 4.f + static_cast<float>(i) * (w + 8.f) / 6.f, base - 76.f,
                  (w + 8.f) / 6.f, 24.f,
                  i % 2 ? SDL_Color{246, 236, 212, 255} : SDL_Color{200, 70, 60, 255});
    } else if (name == "ancient") { // a standing shrine stone with a glowing rune
        block(r, cam, x + 8.f, base - 14.f, w - 16.f, 14.f, {120, 118, 126, 255});
        block(r, cam, x + 30.f, base - 76.f, w - 60.f, 62.f, {142, 140, 150, 255});
        block(r, cam, x + 22.f, base - 86.f, w - 44.f, 12.f, {112, 110, 120, 255});
        for (int i = 0; i < 9; ++i) { // a hollow diamond
            const float half = static_cast<float>(i < 5 ? i : 8 - i) * 3.f;
            for (const float side : {-half, half})
                r.fillRect({x + w * 0.5f - 2.f + side, base - 68.f + static_cast<float>(i) * 4.f,
                            4.f, 4.f},
                           {170, 130, 255, 255}, cam);
        }
    } else if (name == "boat") {
        block(r, cam, x + 8.f, base - 28.f, w - 16.f, 22.f, {128, 80, 48, 255});
        block(r, cam, x + 20.f, base - 8.f, w - 40.f, 8.f, {100, 62, 38, 255});
        block(r, cam, x + w * 0.5f, base - 104.f, 6.f, 76.f, {92, 60, 40, 255}); // mast
        for (int i = 0; i < 5; ++i)                                              // sail
            block(r, cam, x + w * 0.5f - 12.f - static_cast<float>(i) * 9.f,
                  base - 96.f + static_cast<float>(i) * 12.f, 12.f + static_cast<float>(i) * 9.f,
                  12.f, {246, 236, 212, 255});
    } else { // the central monument: a stone plinth holding the first map piece
        block(r, cam, x, base - 22.f, w, 22.f, {146, 142, 138, 255});
        block(r, cam, x + 10.f, base - 46.f, w - 20.f, 24.f, {176, 172, 164, 255});
        block(r, cam, x + 18.f, base - 76.f, w - 36.f, 26.f, {232, 208, 150, 255});
        r.fillRect({x + 24.f, base - 70.f, 6.f, 4.f}, {150, 90, 50, 255}, cam);
        r.fillRect({x + 30.f, base - 66.f, 6.f, 4.f}, {150, 90, 50, 255}, cam);
        r.fillRect({x + 36.f, base - 62.f, 6.f, 6.f}, {200, 60, 50, 255}, cam);
    }
}

} // namespace

HubSession::HubSession(Renderer& renderer, const std::filesystem::path& mapFile)
    : level_(physics_, renderer, mapFile), walker_(level_.spawnFeet()) {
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
}

void HubSession::render(Renderer& r, const Camera& cam, const SpriteSheet& walker) const {
    level_.render(r, cam);
    const SDL_FPoint feet = walker_.feet();
    // Whatever stands further up the screen than the panda is drawn behind it.
    for (const Landmark& l : landmarks_)
        if (l.footprint.y + l.footprint.h <= feet.y)
            drawLandmark(r, cam, l.name, l.footprint);
    r.fillRect({feet.x - 10.f, feet.y - 4.f, 20.f, 5.f}, {0, 0, 0, 70}, cam); // shadow
    r.drawSprite(walker, walker_.frame(), feet.x - 16.f, feet.y - 30.f, walker_.flipped(), cam);
    for (const Landmark& l : landmarks_)
        if (l.footprint.y + l.footprint.h > feet.y)
            drawLandmark(r, cam, l.name, l.footprint);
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
