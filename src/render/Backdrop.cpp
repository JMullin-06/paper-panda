#include "render/Backdrop.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>

namespace pp {

namespace {
constexpr float kMargin = 16.f;  // ambient field extends past the screen so wrapping is invisible

float wrapf(float v, float m) {
  v = std::fmod(v, m);
  return v < 0.f ? v + m : v;
}
}  // namespace

Backdrop::Backdrop(Renderer& renderer, const ThemeDef& theme, int viewW, int viewH)
    : theme_(theme), viewW_(static_cast<float>(viewW)), viewH_(static_cast<float>(viewH)) {
  const auto load = [&](const std::vector<LayerDef>& defs, std::vector<Layer>& out) {
    for (const LayerDef& d : defs) {
      try {
        out.push_back(Layer{renderer.loadImage(d.image), d});
      } catch (const std::exception& e) {
        std::fprintf(stderr, "backdrop: skipping layer '%s': %s\n", d.image.c_str(), e.what());
      }
    }
  };
  load(theme.back, back_);
  load(theme.front, front_);

  if (!theme.paperImage.empty()) {
    try {
      paper_ = renderer.loadImage(theme.paperImage);
    } catch (const std::exception& e) {
      std::fprintf(stderr, "backdrop: skipping paper overlay: %s\n", e.what());
    }
  }

  const AmbientDef& a = theme.ambient;
  if (a.kind != AmbientKind::None && a.count > 0) {
    std::mt19937 rng(0x9E3779B9u);  // fixed seed: the same look every run
    std::uniform_real_distribution<float> px(0.f, viewW_ + 2.f * kMargin);
    std::uniform_real_distribution<float> py(0.f, viewH_ + 2.f * kMargin);
    std::uniform_real_distribution<float> depth(0.5f, 1.5f);
    std::uniform_real_distribution<float> phase(0.f, 2.f * std::numbers::pi_v<float>);
    for (int i = 0; i < a.count; ++i) {
      const std::size_t color = a.colors.empty() ? 0 : static_cast<std::size_t>(rng() % a.colors.size());
      motes_.push_back(Mote{px(rng), py(rng), depth(rng), phase(rng), color});
    }
  }
}

void Backdrop::update(float dt) {
  time_ += dt;
  const AmbientDef& a = theme_.ambient;
  const float w = viewW_ + 2.f * kMargin;
  const float h = viewH_ + 2.f * kMargin;
  for (Mote& m : motes_) {
    m.x = wrapf(m.x + a.wind * m.depth * dt, w);
    m.y = wrapf(m.y + a.fall * m.depth * dt, h);
  }
}

void Backdrop::drawLayer(Renderer& r, const Layer& layer, const Camera& cam, float levelHeight) const {
  const float w = layer.tex.width();
  const float h = layer.tex.height();
  if (w <= 0.f || h <= 0.f) return;

  // Horizontal: scroll at the layer's speed and tile across the view.
  const float off = wrapf(cam.x() * layer.def.parallax + time_ * layer.def.autoscroll, w);
  const float x0 = -std::floor(off);

  // Vertical: short images sit on the bottom edge; taller ones slide as the camera
  // moves through the level, ending bottom-aligned at the bottom of the level.
  float y;
  if (layer.def.anchorGround) {
    y = std::floor(levelHeight - cam.y() - h);
    if (y >= viewH_) return;  // the floor is below the screen
  } else if (h <= viewH_) {
    y = viewH_ - h;
  } else {
    const float range = std::max(0.f, levelHeight - viewH_);
    const float t = range > 0.f ? std::clamp(cam.y() / range, 0.f, 1.f) : 1.f;
    y = std::floor(-(h - viewH_) * t);
  }
  for (float x = x0; x < viewW_; x += w) r.drawImage(layer.tex, {x, y, w, h}, layer.def.tint);
}

void Backdrop::renderBack(Renderer& r, const Camera& cam, float levelHeight) const {
  r.fillGradient({0.f, 0.f, viewW_, viewH_}, theme_.skyTop, theme_.skyBottom, false);
  for (const Layer& l : back_) drawLayer(r, l, cam, levelHeight);
}

void Backdrop::drawAmbient(Renderer& r, const Camera& cam) const {
  if (motes_.empty()) return;
  const Camera screen{viewW_, viewH_};  // zero offset: draw calls act as screen space
  const AmbientDef& a = theme_.ambient;
  const float fw = viewW_ + 2.f * kMargin;
  const float fh = viewH_ + 2.f * kMargin;

  for (const Mote& m : motes_) {
    const float sway = std::sin(time_ * 1.7f + m.phase) * a.sway * m.depth;
    // A little camera drift gives the particles depth.
    const float sx = wrapf(m.x + sway - cam.x() * 0.25f * m.depth, fw) - kMargin;
    const float sy = wrapf(m.y - cam.y() * 0.25f * m.depth, fh) - kMargin;
    const SDL_Color base = a.colors.empty() ? SDL_Color{255, 255, 255, 255} : a.colors[m.color];

    switch (a.kind) {
      case AmbientKind::Leaf: {
        // Flutter: squash the width and height against each other, like a tumbling leaf.
        const float flutter = std::fabs(std::sin(time_ * 4.f + m.phase));
        const float lw = a.size * (1.f + 0.6f * flutter) * (0.7f + 0.3f * m.depth);
        const float lh = std::max(1.f, a.size * 0.6f * (1.2f - 0.6f * flutter));
        r.fillRect({std::floor(sx), std::floor(sy), std::round(lw), std::round(lh)}, base, screen);
        break;
      }
      case AmbientKind::Mote: {
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 2.f + m.phase * 3.f);
        SDL_Color glow = base;
        glow.a = static_cast<Uint8>(40.f * pulse);
        SDL_Color core = base;
        core.a = static_cast<Uint8>(90.f + 165.f * pulse);
        r.fillRect({std::floor(sx) - 2.f, std::floor(sy) - 2.f, a.size + 4.f, a.size + 4.f}, glow, screen);
        r.fillRect({std::floor(sx), std::floor(sy), a.size, a.size}, core, screen);
        break;
      }
      case AmbientKind::Snow: {
        const float s = std::max(1.f, std::round(a.size * (0.6f + 0.4f * m.depth)));
        r.fillRect({std::floor(sx), std::floor(sy), s, s}, base, screen);
        break;
      }
      case AmbientKind::None:
        break;
    }
  }
}

void Backdrop::renderFront(Renderer& r, const Camera& cam, float levelHeight) const {
  drawAmbient(r, cam);
  for (const Layer& l : front_) drawLayer(r, l, cam, levelHeight);

  if (theme_.vignette > 0.f) {
    const Uint8 alpha = static_cast<Uint8>(theme_.vignette * 255.f);
    const SDL_Color dark{20, 12, 8, alpha};
    const SDL_Color clear{20, 12, 8, 0};
    const float e = 96.f;
    r.fillGradient({0.f, 0.f, e, viewH_}, dark, clear, true);           // left
    r.fillGradient({viewW_ - e, 0.f, e, viewH_}, clear, dark, true);    // right
    r.fillGradient({0.f, 0.f, viewW_, e * 0.6f}, dark, clear, false);   // top
    r.fillGradient({0.f, viewH_ - e * 0.6f, viewW_, e * 0.6f}, clear, dark, false);  // bottom
  }

  if (paper_) {  // fixed to the screen: it is the "page", not part of the world
    const float tw = paper_.width();
    const float th = paper_.height();
    const SDL_Color tint{255, 255, 255, static_cast<Uint8>(theme_.paperAlpha * 255.f)};
    for (float y = 0.f; y < viewH_; y += th) {
      for (float x = 0.f; x < viewW_; x += tw) r.drawImage(paper_, {x, y, tw, th}, tint);
    }
  }
}

}  // namespace pp