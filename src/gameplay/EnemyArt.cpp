#include "gameplay/EnemyArt.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace pp {

std::optional<EnemyLook> parseEnemyLook(std::string_view name) {
    if (name == "beetle")
        return EnemyLook::Beetle;
    if (name == "boar")
        return EnemyLook::Boar;
    if (name == "archer")
        return EnemyLook::Archer;
    if (name == "bat")
        return EnemyLook::Bat;
    if (name == "ironBeetle")
        return EnemyLook::IronBeetle;
    return std::nullopt;
}

namespace {

constexpr SDL_Color kEdge{34, 24, 30, 255};
constexpr SDL_Color kWhite{255, 255, 255, 255};
constexpr SDL_Color kPupil{30, 16, 16, 255};
constexpr SDL_Color kIvory{244, 232, 200, 255};

SDL_Color shade(SDL_Color c, float k) {
    const auto f = [k](Uint8 v) {
        return static_cast<Uint8>(std::clamp(static_cast<float>(v) * k, 0.f, 255.f));
    };
    return {f(c.r), f(c.g), f(c.b), c.a};
}

// Collects parts in "facing right" coordinates: u from the hitbox's left, v from its top.
class Sketch {
  public:
    explicit Sketch(const EnemyPose& p) : pose_(p) {}
    void add(float u, float v, float w, float h, SDL_Color c) {
        parts_.push_back({{u, v, w, h}, c});
    }
    void draw(Renderer& r, const Camera& cam) const {
        const float left = pose_.feet.x - pose_.width * 0.5f;
        const float top = pose_.feet.y - pose_.height;
        const auto place = [&](const SDL_FRect& q) {
            const float u = pose_.facing > 0 ? q.x : pose_.width - q.x - q.w;
            return SDL_FRect{left + u, top + q.y, q.w, q.h};
        };
        for (const Part& p : parts_) {
            const SDL_FRect d = place(p.rect);
            r.fillRect({d.x - 1.f, d.y - 1.f, d.w + 2.f, d.h + 2.f}, kEdge, cam);
        }
        for (const Part& p : parts_) {
            SDL_Color c = p.color;
            if (pose_.override) { // keep a little of each part's shading so the shape stays
                const float light = (c.r + c.g + c.b) / 765.f;
                c = shade(*pose_.override, 0.7f + 0.35f * light);
            }
            r.fillRect(place(p.rect), c, cam);
        }
    }

  private:
    struct Part {
        SDL_FRect rect;
        SDL_Color color;
    };
    const EnemyPose& pose_;
    std::vector<Part> parts_;
};

// Legs that step in turn while walking.
void legs(Sketch& s, const EnemyPose& p, int count, float from, float spacing, float len,
          SDL_Color c) {
    for (int i = 0; i < count; ++i) {
        const float lift =
            p.moving && std::sin(p.time * 14.f + static_cast<float>(i) * 3.14f) > 0.f ? 2.f : 0.f;
        const float u = from + spacing * static_cast<float>(i);
        s.add(u, p.height - len, 3.f, len - lift, c);
        s.add(u, p.height - 2.f - lift, 5.f, 2.f, c);
    }
}

void eye(Sketch& s, float u, float v, SDL_Color white) {
    s.add(u, v, 5.f, 5.f, white);
    s.add(u + 2.f, v + 1.f, 2.f, 3.f, kPupil);
}

void beetle(Sketch& s, const EnemyPose& p, bool iron) {
    const float w = p.width, h = p.height;
    const SDL_Color c = p.color, dark = shade(c, 0.6f), light = shade(c, 1.35f);
    legs(s, p, 3, 2.f, (w - 12.f) / 2.f, 6.f, dark);
    // Domed shell in three tiers, with a seam and a highlight.
    s.add(5.f, 0.f, w - 15.f, 4.f, c);
    s.add(2.f, 3.f, w - 9.f, 5.f, c);
    s.add(0.f, 7.f, w - 5.f, h - 12.f, c);
    s.add(6.f, 2.f, 6.f, 2.f, light);
    s.add(w * 0.42f, 1.f, 2.f, h - 6.f, dark);
    if (iron) { // riveted bands
        for (const float v : {6.f, h - 9.f}) {
            s.add(1.f, v, w - 7.f, 2.f, dark);
            for (float u = 4.f; u < w - 8.f; u += 7.f)
                s.add(u, v, 2.f, 2.f, {214, 220, 232, 255});
        }
    } else { // leaf-green spots
        s.add(5.f, 8.f, 4.f, 3.f, light);
        s.add(w * 0.55f, 6.f, 3.f, 3.f, light);
    }
    // Head, antennae and pincers
    s.add(w - 9.f, 6.f, 9.f, h - 11.f, dark);
    s.add(w - 4.f, 1.f, 2.f, 6.f, dark);
    s.add(w - 2.f, 0.f, 4.f, 2.f, dark);
    s.add(w, h - 8.f, 4.f, 2.f, kIvory);
    s.add(w, h - 5.f, 3.f, 2.f, kIvory);
    eye(s, w - 7.f, 7.f, {255, 240, 150, 255});
}

void boar(Sketch& s, const EnemyPose& p) {
    const float w = p.width, h = p.height;
    const SDL_Color c = p.color, dark = shade(c, 0.55f), light = shade(c, 1.25f);
    legs(s, p, 4, 3.f, (w - 13.f) / 3.f, 8.f, dark);
    // Heavy shoulders, lower hips
    s.add(2.f, 7.f, w - 12.f, h - 13.f, c);
    s.add(8.f, 3.f, w - 17.f, 6.f, c);
    s.add(4.f, h - 9.f, w - 16.f, 3.f, light);  // belly
    for (float u = 6.f; u < w - 10.f; u += 4.f) // bristle crest
        s.add(u, u > 9.f ? -1.f : 3.f, 2.f, 5.f, {70, 34, 26, 255});
    s.add(-1.f, 7.f, 3.f, 2.f, dark); // tail
    s.add(-3.f, 5.f, 2.f, 3.f, dark);
    // Head, ear, snout and tusks
    s.add(w - 13.f, 6.f, 11.f, h - 12.f, c);
    s.add(w - 12.f, 2.f, 4.f, 5.f, dark);
    s.add(w - 3.f, 11.f, 6.f, 7.f, {214, 128, 112, 255});
    s.add(w, 13.f, 2.f, 2.f, kPupil);
    s.add(w - 4.f, h - 9.f, 7.f, 2.f, kIvory);
    s.add(w + 1.f, h - 13.f, 2.f, 5.f, kIvory);
    eye(s, w - 9.f, 7.f, {255, 90, 70, 255});
}

void archer(Sketch& s, const EnemyPose& p) {
    const float w = p.width, h = p.height;
    const SDL_Color c = p.color, dark = shade(c, 0.6f);
    const SDL_Color cloak{84, 112, 62, 255}, cloakDark{56, 78, 44, 255};
    legs(s, p, 2, 5.f, w - 14.f, 8.f, cloakDark);
    s.add(1.f, 9.f, 5.f, h - 17.f, {120, 78, 44, 255}); // quiver
    s.add(1.f, 5.f, 2.f, 5.f, kIvory);
    s.add(4.f, 6.f, 2.f, 4.f, kIvory);
    s.add(4.f, 11.f, w - 8.f, h - 18.f, c); // tunic
    s.add(4.f, h - 12.f, w - 8.f, 3.f, dark);
    s.add(3.f, 9.f, 7.f, h - 15.f, cloak);
    s.add(5.f, 0.f, w - 9.f, 4.f, cloak); // hood
    s.add(3.f, 3.f, w - 6.f, 8.f, cloak);
    s.add(9.f, 4.f, w - 11.f, 6.f, {226, 190, 146, 255}); // face in the hood
    eye(s, w - 8.f, 4.f, kWhite);
    // Bow held forward, with its string
    s.add(w - 1.f, 7.f, 3.f, 3.f, {140, 92, 50, 255});
    s.add(w + 2.f, 10.f, 3.f, h - 20.f, {140, 92, 50, 255});
    s.add(w - 1.f, h - 10.f, 3.f, 3.f, {140, 92, 50, 255});
    s.add(w - 2.f, 10.f, 1.f, h - 20.f, kIvory);
    s.add(w - 7.f, h * 0.5f, 8.f, 3.f, dark); // bow arm
}

void bat(Sketch& s, const EnemyPose& p) {
    const float w = p.width, h = p.height;
    const SDL_Color c = p.color, dark = shade(c, 0.65f), paper = shade(c, 1.45f);
    const float flap = std::round(std::sin(p.time * 18.f) * 4.f);
    // Folded-paper wings: stepped panels with a crease
    for (const int side : {-1, 1}) {
        const float root = side < 0 ? 3.f : w - 3.f;
        for (int i = 0; i < 3; ++i) {
            const float fi = static_cast<float>(i);
            const float u = side < 0 ? root - 5.f * (fi + 1.f) : root + 5.f * fi;
            const float v = 2.f + flap * (fi + 1.f) / 3.f;
            s.add(u, v, 5.f, 8.f - fi * 2.f, i % 2 == 0 ? paper : c);
            s.add(u, v, 5.f, 1.f, dark);
        }
    }
    s.add(4.f, 2.f, w - 8.f, h - 3.f, c);
    s.add(4.f, -3.f, 3.f, 6.f, c); // ears
    s.add(w - 7.f, -3.f, 3.f, 6.f, c);
    eye(s, 5.f, 4.f, {255, 220, 90, 255});
    eye(s, w - 9.f, 4.f, {255, 220, 90, 255});
    s.add(8.f, h - 4.f, 1.f, 3.f, kIvory); // fangs
    s.add(w - 9.f, h - 4.f, 1.f, 3.f, kIvory);
}

} // namespace

void drawEnemy(Renderer& r, const Camera& cam, EnemyLook look, const EnemyPose& pose) {
    Sketch s(pose);
    switch (look) {
    case EnemyLook::Beetle:
        beetle(s, pose, false);
        break;
    case EnemyLook::IronBeetle:
        beetle(s, pose, true);
        // The shield that blocks frontal hits
        s.add(pose.width - 1.f, 1.f, 6.f, pose.height - 4.f,
              pose.shieldFlash ? kWhite : SDL_Color{190, 198, 214, 255});
        s.add(pose.width + 1.f, pose.height * 0.4f, 2.f, 4.f, {110, 118, 136, 255});
        break;
    case EnemyLook::Boar:
        boar(s, pose);
        break;
    case EnemyLook::Archer:
        archer(s, pose);
        break;
    case EnemyLook::Bat:
        bat(s, pose);
        break;
    }
    s.draw(r, cam);
}

} // namespace pp
