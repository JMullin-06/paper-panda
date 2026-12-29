#include "hub/HubSession.hpp"

#include "world/TiledMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace pp::hub {
namespace {

constexpr SDL_Color kLampLight{255, 190, 110, 255};
constexpr SDL_Color kShrineLight{140, 105, 255, 255};
constexpr float kMoteInterval = 0.12f;

Uint8 toAlpha(float v) {
    return static_cast<Uint8>(std::clamp(v, 0.f, 1.f) * 255.f);
}

// A soft light centred on a world position, added to whatever is being drawn on.
void addLight(Renderer& r, const Texture& lamp, const Camera& cam, SDL_FPoint at, float radius,
              SDL_Color color, float strength) {
    const SDL_FPoint p = cam.toScreen(at.x - radius, at.y - radius);
    r.drawImage(lamp, {p.x, p.y, radius * 2.f, radius * 2.f},
                {color.r, color.g, color.b, toAlpha(strength)});
}

// The parts of `whole` not covered by `hole`: up to four rectangles (the rest are empty).
std::array<SDL_FRect, 4> around(const SDL_FRect& whole, const SDL_FRect& hole) {
    SDL_FRect cut{};
    if (!SDL_GetRectIntersectionFloat(&whole, &hole, &cut))
        return {whole, {}, {}, {}};
    const float right = whole.x + whole.w, bottom = whole.y + whole.h;
    return {{{whole.x, whole.y, whole.w, cut.y - whole.y},
             {whole.x, cut.y + cut.h, whole.w, bottom - cut.y - cut.h},
             {whole.x, cut.y, cut.x - whole.x, cut.h},
             {cut.x + cut.w, cut.y, right - cut.x - cut.w, cut.h}}};
}

} // namespace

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
            const auto glowFile = artDir / (o->name + "_glow.png");
            if (!glows_.count(o->name) && std::filesystem::exists(glowFile))
                glows_.emplace(o->name, renderer.loadImage(glowFile.string()));
            const auto glow = glows_.find(o->name);
            landmarks_.push_back({o->name, o->bounds, &found->second,
                                  glow == glows_.end() ? nullptr : &glow->second,
                                  o->properties.getString("faces")});
        }
    }
    // Scenery is drawn with the ground: it stands where nobody can walk.
    for (const TiledObject* o : level_.objectsOfType("Scenery")) {
        auto found = art_.find(o->name);
        if (found == art_.end()) {
            Texture image = renderer.loadImage((artDir / (o->name + ".png")).string());
            const int w = static_cast<int>(image.width()), h = static_cast<int>(image.height());
            found = art_.emplace(o->name, SpriteSheet{std::move(image), w, h}).first;
        }
        scenery_.push_back({o->name, o->bounds, &found->second, nullptr, {}});
    }
    // Far to near, so each mountain stands in front of the ones behind it.
    std::stable_sort(scenery_.begin(), scenery_.end(), [](const Landmark& a, const Landmark& b) {
        return a.footprint.y + a.footprint.h < b.footprint.y + b.footprint.h;
    });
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
    lamp_ = renderer.createRadialLight();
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

    // Motes drift up from the Shrine's floor. Spread by the golden ratio, so no two
    // in a row come from the same spot.
    motes_.update(dt);
    moteTimer_ += dt;
    if (const Landmark* shrine = find("ancient"); shrine && moteTimer_ >= kMoteInterval) {
        moteTimer_ -= kMoteInterval;
        ++motesMade_;
        const float u = std::fmod(static_cast<float>(motesMade_) * 0.618034f, 1.f);
        const float v = std::fmod(static_cast<float>(motesMade_) * 0.381966f * 2.3f, 1.f);
        const SDL_FRect& f = shrine->footprint;
        const SDL_Color color =
            motesMade_ % 3 == 0 ? SDL_Color{150, 210, 255, 230} : SDL_Color{190, 150, 255, 230};
        motes_.burst({f.x + 8.f + u * (f.w - 16.f), f.y + 6.f + v * (f.h - 20.f)}, 1, color, 8.f,
                     2.2f, {0.f, -16.f}, -4.f);
    }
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

float HubSession::bobOf(const Landmark& l) const {
    // The boat rides the water.
    return l.name == "boat" ? std::round(std::sin(time_ * 2.f) * 1.5f) : 0.f;
}

void HubSession::drawShadows(Renderer& r, const Camera& cam, const Lighting& light) const {
    // The sun sets over the port in the west, so shadows fall to the east.
    for (const Landmark& l : landmarks_) {
        if (l.name == "boat")
            continue; // on the water
        const SDL_FRect& f = l.footprint;
        const float dx = l.artRect().h * light.shadowLength, dy = dx * 0.35f;
        const std::array<SDL_FPoint, 6> shape{{{f.x, f.y},
                                               {f.x + f.w, f.y},
                                               {f.x + f.w + dx, f.y + dy},
                                               {f.x + f.w + dx, f.y + f.h + dy},
                                               {f.x + dx, f.y + f.h + dy},
                                               {f.x, f.y + f.h}}};
        r.fillPolygon(shape, light.shadow, cam);
    }
}

void HubSession::drawLight(Renderer& r, const Camera& cam, const Lighting& light) const {
    const SDL_Color a = light.ambient;
    if (a.r == 255 && a.g == 255 && a.b == 255)
        return; // full daylight
    const int w = static_cast<int>(cam.viewW()), h = static_cast<int>(cam.viewH());
    if (static_cast<int>(lightMap_.width()) != w || static_cast<int>(lightMap_.height()) != h)
        lightMap_ = r.createLightMap(w, h);
    r.fillLightMap(lightMap_, a, [&] {
        for (const Landmark& l : landmarks_) {
            const SDL_FRect& f = l.footprint;
            if (l.name == "ancient") {
                addLight(r, lamp_, cam, {f.x + f.w * 0.5f, f.y + f.h * 0.5f}, 150.f, kShrineLight,
                         0.5f + 0.5f * light.lamps);
            } else if (l.name == "lantern") {
                addLight(r, lamp_, cam, {f.x + f.w * 0.5f, f.y}, 78.f, kLampLight, light.lamps);
            } else if (l.glow) { // light spilling from the front of a building or the boat
                SDL_FPoint at{f.x + f.w * 0.5f, f.y + f.h};
                if (l.faces == "west")
                    at = {f.x, f.y + f.h * 0.5f};
                else if (l.faces == "east")
                    at = {f.x + f.w, f.y + f.h * 0.5f};
                const float radius = l.name == "colosseum" ? 130.f : 70.f;
                addLight(r, lamp_, cam, at, radius, kLampLight, 0.85f * light.lamps);
            }
        }
    });
    r.drawImage(lightMap_, {0.f, 0.f, cam.viewW(), cam.viewH()});
}

void HubSession::drawGlows(Renderer& r, const Camera& cam, const Lighting& light) const {
    const SDL_FPoint feet = walker_.feet();
    const SDL_FRect panda{feet.x - 11.f, feet.y - 30.f, 22.f, 32.f};
    for (const Landmark& l : landmarks_) {
        const bool shrine = l.name == "ancient";
        // The Shrine's runes shine even by day.
        const float strength = shrine ? 0.4f + 0.6f * light.lamps : light.lamps;
        const Uint8 seen = alphaOf(l);
        const SDL_FRect art = l.artRect();
        if (l.glow && strength > 0.f) {
            const SDL_FRect picture{art.x, art.y + bobOf(l), art.w, art.h};
            // Drawn after the panda, so leave a gap where the panda stands in front.
            const bool behindPanda = !drawnOverPanda(feet, l.footprint);
            for (const SDL_FRect& part : around(picture, behindPanda ? panda : SDL_FRect{})) {
                if (part.w <= 0.f || part.h <= 0.f)
                    continue;
                const SDL_FPoint p = cam.toScreen(part.x, part.y);
                r.drawRegion(*l.glow, {part.x - picture.x, part.y - picture.y, part.w, part.h},
                             {p.x, p.y, part.w, part.h},
                             toAlpha(strength * static_cast<float>(seen) / 255.f));
            }
        }
        if (l.name == "lantern" && light.lamps > 0.f) {
            addLight(r, lamp_, cam, {art.x + art.w * 0.5f, art.y + 11.f}, 20.f, kLampLight,
                     0.55f * light.lamps);
        } else if (shrine) {
            const float pulse = 0.5f + 0.5f * std::sin(time_ * 2.5f);
            const float cx = art.x + art.w * 0.5f, cy = art.y + art.h - 58.f; // see art_ancient
            const float fade = static_cast<float>(seen) / 255.f;
            addLight(r, lamp_, cam, {cx, cy + 10.f}, 118.f, kShrineLight,
                     (0.11f + 0.21f * light.lamps + 0.03f * pulse) * fade);
            addLight(r, lamp_, cam, {cx, cy}, 22.f, {214, 190, 255, 255},
                     (0.08f + 0.22f * pulse) * fade); // the crystal breathes
        }
    }
    motes_.render(r, cam);
}

void HubSession::render(Renderer& r, const Camera& cam, const SpriteSheet& walker,
                        const Lighting& light) const {
    level_.render(r, cam);
    for (const Landmark& s : scenery_) {
        const SDL_FRect at = s.artRect();
        r.drawSprite(*s.art, 0, at.x, at.y, false, cam);
    }
    drawShadows(r, cam, light);
    const SDL_FPoint feet = walker_.feet();
    const auto drawLandmark = [&](const Landmark& l) {
        const SDL_FRect at = l.artRect();
        r.drawSprite(*l.art, 0, at.x, at.y + bobOf(l), false, cam, 1.f, 1.f, alphaOf(l));
    };
    for (const Landmark& l : landmarks_)
        if (!drawnOverPanda(feet, l.footprint))
            drawLandmark(l);
    r.fillRect({feet.x - 10.f, feet.y - 4.f, 20.f, 5.f}, {0, 0, 0, 70}, cam); // shadow
    r.drawSprite(walker, walker_.frame(), feet.x - 16.f, feet.y - 30.f, walker_.flipped(), cam);
    for (const Landmark& l : landmarks_)
        if (drawnOverPanda(feet, l.footprint))
            drawLandmark(l);

    drawLight(r, cam, light);
    if (light.sky.a > 0) // the colour of the sky, hanging over the far side of the view
        r.fillGradient({0.f, 0.f, cam.viewW(), cam.viewH() * 0.55f}, light.sky,
                       {light.sky.r, light.sky.g, light.sky.b, 0}, false);
    drawGlows(r, cam, light);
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
