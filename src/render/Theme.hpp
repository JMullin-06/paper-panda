#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace pp {

struct LayerDef {
  std::string image;
  float parallax = 0.5f;   // 0 = fixed to the screen, 1 = moves with the world
  float autoscroll = 0.f;  // extra px/s drift (mist)
  SDL_Color tint{255, 255, 255, 255};  // multiplies color and alpha
  // false: sits on the bottom of the screen. true ("anchor": "ground"): sits on the bottom of
  // the level and scrolls away with it, so it can never rise over the play area.
  bool anchorGround = false;
};

enum class AmbientKind { None, Leaf, Mote, Snow };

struct AmbientDef {
  AmbientKind kind = AmbientKind::None;
  int count = 0;
  std::vector<SDL_Color> colors;
  float fall = 20.f;  // px/s downward (negative rises)
  float wind = 10.f;  // px/s sideways
  float sway = 12.f;  // px of side-to-side drift
  float size = 3.f;
};

// How an island's level select looks. No art folder: the plain cards.
struct SelectDef {
  std::string art;                        // folder of images
  SDL_Color ink{60, 45, 35, 255};         // text on the plates
  SDL_Color highlight{250, 205, 80, 255}; // around the selection
  SDL_Color pressed{215, 155, 60, 255};
  SDL_Color resting{175, 170, 160, 255};  // around a locked card
};

// The look of a world (or a single level).
struct ThemeDef {
  std::string id;
  SDL_Color skyTop{200, 215, 200, 255};
  SDL_Color skyBottom{236, 230, 208, 255};
  std::vector<LayerDef> back;   // behind the level, far to near
  std::vector<LayerDef> front;  // in front of the level, under the HUD
  AmbientDef ambient;
  SDL_Color tileTint{255, 255, 255, 255};  // multiplies the tile layers
  float vignette = 0.f;                    // 0..1 edge darkening
  std::string paperImage;                  // optional grain overlay
  float paperAlpha = 0.5f;
  SDL_Color accent{120, 160, 80, 255};     // level select cards
  SelectDef select;                        // level select of the world with this id
};

class ThemeDatabase {
public:
  // A missing file is not an error (the game just keeps its plain look);
  // a malformed one throws std::runtime_error naming the file and the problem.
  static ThemeDatabase load(const std::filesystem::path& file);

  const ThemeDef* find(const std::string& id) const;  // nullptr if unknown
  // The theme id for a level: a per-level override if present, else the world id.
  std::string themeFor(const std::string& worldId, int levelNumber) const;

private:
  std::unordered_map<std::string, ThemeDef> themes_;
  std::unordered_map<std::string, std::string> overrides_;  // "world/NN" -> theme id
};

}  // namespace pp