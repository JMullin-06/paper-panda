#pragma once
#include "core/Camera.hpp"
#include "render/Renderer.hpp"
#include "render/Theme.hpp"
#include <cstddef>
#include <vector>

namespace pp {

// The visual setting of a level: sky, parallax layers, ambient particles and
// screen overlays. Purely cosmetic and screen-space. Must be destroyed before
// the Renderer (it owns textures). Missing images are skipped with a warning.
class Backdrop {
public:
  Backdrop(Renderer& renderer, const ThemeDef& theme, int viewW, int viewH);

  void update(float dt);  // ambient motion and autoscroll (once per rendered frame)

  // Sky and the layers behind the level. Draw before the level.
  void renderBack(Renderer& r, const Camera& cam, float levelHeight) const;
  // Ambient particles, foreground layers, vignette and paper grain. Draw after
  // the level and entities, before the HUD.
  void renderFront(Renderer& r, const Camera& cam, float levelHeight) const;

private:
  struct Layer {
    Texture tex;
    LayerDef def;
  };
  struct Mote {
    float x, y;      // position in the wrapped ambient field
    float depth;     // 0.5 (far, slow) .. 1.5 (near, fast)
    float phase;
    std::size_t color;
  };

  void drawLayer(Renderer& r, const Layer& layer, const Camera& cam, float levelHeight) const;
  void drawAmbient(Renderer& r, const Camera& cam) const;

  ThemeDef theme_;
  std::vector<Layer> back_;
  std::vector<Layer> front_;
  Texture paper_;
  std::vector<Mote> motes_;
  float viewW_, viewH_;
  float time_ = 0.f;
};

}  // namespace pp