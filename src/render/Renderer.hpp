#pragma once
#include "core/Camera.hpp"
#include "core/SdlDeleters.hpp"
#include "render/Texture.hpp"
#include <memory>
#include <string>

namespace pp {

// Thin wrapper over SDL_Renderer. All draw calls take world coordinates and a
// Camera, so gameplay code never does screen-space math.
class Renderer {
public:
  Renderer(SDL_Window* window, int logicalW, int logicalH);

  void beginFrame(SDL_Color clear);
  void endFrame();

  // Real artwork path (BMP only for now; see notes on PNG).
  Texture loadBMP(const std::string& path);
  // Procedural placeholder sheet so the game runs with no asset files.
  SpriteSheet createPlaceholderSheet(int frames, int frameW, int frameH, SDL_Color body);

  void drawSprite(const SpriteSheet& sheet, int frame, float worldX, float worldY,
                  bool flipX, const Camera& cam);
  void fillRect(const SDL_FRect& worldRect, SDL_Color color, const Camera& cam);

private:
  std::unique_ptr<SDL_Renderer, SdlDeleter> renderer_;
};

}  // namespace pp