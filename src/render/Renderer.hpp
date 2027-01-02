#pragma once
#include "core/Camera.hpp"
#include "core/SdlDeleters.hpp"
#include "render/Texture.hpp"

#include <functional>
#include <memory>
#include <span>
#include <string>

namespace pp {

// Thin wrapper over SDL_Renderer. All draw calls take world coordinates and a
// Camera, so gameplay code never does screen-space math.
class Renderer {
  public:
    Renderer(SDL_Window* window, int logicalW, int logicalH);

    void setVSync(bool on);
    // true: whole-number scales only (pixel-perfect, borders); false: scale to fit. Below the
    // logical size there is no whole-number scale, so the picture is shrunk to fit instead.
    void setIntegerScaling(bool on);
    // Call when the output's pixel size changes, so the choice above is made again.
    void refreshPresentation();
    SDL_RendererLogicalPresentation presentation() const; // the mode in use

    // Where the logical picture lands, as fractions of the output (letterbox and scaling).
    SDL_FRect presentationArea() const;

    // Rewrites a mouse event's window coordinates into logical ones (letterbox and scaling).
    void toLogical(SDL_Event& e);

    void beginFrame(SDL_Color clear);
    void endFrame();

    // PNG (and other stb-supported formats) via stb_image.
    Texture loadImage(const std::string& path);
    SpriteSheet loadSpriteSheet(const std::string& path, int frameW, int frameH);
    // Procedural placeholder sheet so the game runs with no asset files.
    SpriteSheet createPlaceholderSheet(int frames, int frameW, int frameH, SDL_Color body);

    void drawSprite(const SpriteSheet& sheet, int frame, float worldX, float worldY, bool flipX,
                    const Camera& cam, float scaleX = 1.f, float scaleY = 1.f, Uint8 alpha = 255);
    // Screen-space image (backgrounds, overlays). `tint` multiplies color and alpha.
    void drawImage(const Texture& tex, const SDL_FRect& dst,
                   SDL_Color tint = SDL_Color{255, 255, 255, 255});
    // Screen-space two-color gradient (sky, vignette). `horizontal`: from left to right.
    void fillGradient(const SDL_FRect& rect, SDL_Color from, SDL_Color to, bool horizontal);
    // Multiplies a sprite sheet's colors (per-world palette).
    void setSpriteTint(const SpriteSheet& sheet, SDL_Color tint);
    void fillRect(const SDL_FRect& worldRect, SDL_Color color, const Camera& cam);
    void strokeRect(const SDL_FRect& worldRect, SDL_Color color, const Camera& cam);

    // --- lighting ---
    // A soft round white light; draw it with drawImage, tinted, to add light.
    Texture createRadialLight();
    // A w x h light map: fill it with fillLightMap, then drawImage it to multiply the scene.
    Texture createLightMap(int w, int h);
    // Clears the map to `ambient` and runs `lights` with it as the target.
    void fillLightMap(const Texture& map, SDL_Color ambient, const std::function<void()>& lights);
    // Part of an image, in screen space.
    void drawRegion(const Texture& tex, const SDL_FRect& src, const SDL_FRect& dst, Uint8 alpha);
    // A filled convex polygon, in world coordinates.
    void fillPolygon(std::span<const SDL_FPoint> points, SDL_Color color, const Camera& cam);

    // SDL's built-in 8x8 debug font, in logical (screen) coordinates.
    void drawDebugText(float x, float y, const std::string& text,
                       SDL_Color color = SDL_Color{40, 30, 20, 255});

    // Text on a small paper plate, readable over any background.
    void drawLabel(float x, float y, const std::string& text);

  private:
    std::unique_ptr<SDL_Renderer, SdlDeleter> renderer_;
    int logicalW_ = 0;
    int logicalH_ = 0;
    bool integerScaling_ = false;
};

} // namespace pp