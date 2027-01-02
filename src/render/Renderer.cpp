#include "render/Renderer.hpp"
// The stb_image implementation is compiled in third_party/stb/stb_image.cpp.
// Do NOT define STB_IMAGE_IMPLEMENTATION here (duplicate symbols).
#include <stb_image.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace pp {

namespace {
[[noreturn]] void fail(const char* what) {
    throw std::runtime_error(std::string(what) + ": " + SDL_GetError());
}
} // namespace

Renderer::Renderer(SDL_Window* window, int logicalW, int logicalH) {
    logicalW_ = logicalW;
    logicalH_ = logicalH;
    renderer_.reset(SDL_CreateRenderer(window, nullptr));
    if (!renderer_)
        fail("SDL_CreateRenderer failed");
    SDL_SetRenderVSync(renderer_.get(), 1);
    SDL_SetRenderLogicalPresentation(renderer_.get(), logicalW, logicalH,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    // Alpha is used by slash effects, particles and health bars.
    SDL_SetRenderDrawBlendMode(renderer_.get(), SDL_BLENDMODE_BLEND);
}

void Renderer::setVSync(bool on) {
    SDL_SetRenderVSync(renderer_.get(), on ? 1 : 0);
}

void Renderer::setIntegerScaling(bool on) {
    integerScaling_ = on;
    refreshPresentation();
}

void Renderer::refreshPresentation() {
    int w = 0, h = 0;
    const bool fits =
        SDL_GetRenderOutputSize(renderer_.get(), &w, &h) && w >= logicalW_ && h >= logicalH_;
    SDL_SetRenderLogicalPresentation(renderer_.get(), logicalW_, logicalH_,
                                     integerScaling_ && fits ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
                                                             : SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

SDL_RendererLogicalPresentation Renderer::presentation() const {
    int w = 0, h = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(renderer_.get(), &w, &h, &mode);
    return mode;
}

SDL_FRect Renderer::presentationArea() const {
    int w = 0, h = 0;
    SDL_FRect shown{};
    if (!SDL_GetRenderOutputSize(renderer_.get(), &w, &h) || w <= 0 || h <= 0 ||
        !SDL_GetRenderLogicalPresentationRect(renderer_.get(), &shown)) {
        return {0.f, 0.f, 1.f, 1.f};
    }
    const auto fw = static_cast<float>(w), fh = static_cast<float>(h);
    return {shown.x / fw, shown.y / fh, shown.w / fw, shown.h / fh};
}

void Renderer::toLogical(SDL_Event& e) {
    SDL_ConvertEventToRenderCoordinates(renderer_.get(), &e);
}

void Renderer::beginFrame(SDL_Color c) {
    SDL_SetRenderDrawColor(renderer_.get(), c.r, c.g, c.b, c.a);
    SDL_RenderClear(renderer_.get());
}

void Renderer::endFrame() {
    SDL_RenderPresent(renderer_.get());
}

Texture Renderer::loadImage(const std::string& path) {
    int w = 0, h = 0, comp = 0;
    std::unique_ptr<unsigned char, void (*)(void*)> pixels(
        stbi_load(path.c_str(), &w, &h, &comp, 4), &stbi_image_free);
    if (!pixels) {
        throw std::runtime_error("Failed to load image '" + path + "': " + stbi_failure_reason());
    }
    // The surface only wraps the pixels; the texture copies them.
    std::unique_ptr<SDL_Surface, SdlDeleter> surf(
        SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels.get(), w * 4));
    if (!surf)
        fail("SDL_CreateSurfaceFrom failed");
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_.get(), surf.get());
    if (!tex)
        fail("SDL_CreateTextureFromSurface failed");
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    return Texture(tex);
}

SpriteSheet Renderer::loadSpriteSheet(const std::string& path, int frameW, int frameH) {
    SpriteSheet sheet{loadImage(path), frameW, frameH, {}};
    int w = 0, h = 0, comp = 0;
    std::unique_ptr<unsigned char, void (*)(void*)> pixels(
        stbi_load(path.c_str(), &w, &h, &comp, 4), &stbi_image_free);
    int x0 = frameW, y0 = frameH, x1 = 0, y1 = 0;
    for (int y = 0; pixels && y < std::min(h, frameH); ++y) {
        for (int x = 0; x < std::min(w, frameW); ++x) {
            if (pixels.get()[(y * w + x) * 4 + 3] == 0)
                continue;
            x0 = std::min(x0, x);
            y0 = std::min(y0, y);
            x1 = std::max(x1, x + 1);
            y1 = std::max(y1, y + 1);
        }
    }
    const auto f = [](int v) { return static_cast<float>(v); };
    sheet.content = x1 > x0 ? SDL_FRect{f(x0), f(y0), f(x1 - x0), f(y1 - y0)}
                            : SDL_FRect{0.f, 0.f, f(frameW), f(frameH)}; // an empty frame
    return sheet;
}

SpriteSheet Renderer::createPlaceholderSheet(int frames, int frameW, int frameH, SDL_Color body) {
    std::unique_ptr<SDL_Surface, SdlDeleter> surf(
        SDL_CreateSurface(frameW * frames, frameH, SDL_PIXELFORMAT_RGBA32));
    if (!surf)
        fail("SDL_CreateSurface failed");
    SDL_FillSurfaceRect(surf.get(), nullptr, SDL_MapSurfaceRGBA(surf.get(), 0, 0, 0, 0));

    const Uint32 bodyC = SDL_MapSurfaceRGBA(surf.get(), body.r, body.g, body.b, 255);
    const Uint32 tailC = SDL_MapSurfaceRGBA(surf.get(), body.r / 2, body.g / 2, body.b / 2, 255);
    const Uint32 footC = SDL_MapSurfaceRGBA(surf.get(), 60, 40, 30, 255);
    const Uint32 bladeC = SDL_MapSurfaceRGBA(surf.get(), 235, 238, 245, 255);

    for (int f = 0; f < frames; ++f) {
        const int ox = f * frameW;
        const int bodyH = frameH * 5 / 8;
        // Body, plus a dark "tail" on the LEFT so horizontal flipping is visible.
        SDL_Rect b{ox + frameW / 4, frameH / 8, frameW / 2, bodyH};
        SDL_Rect t{ox + 2, frameH / 4, frameW / 5, frameH / 4};
        SDL_FillSurfaceRect(surf.get(), &b, bodyC);
        SDL_FillSurfaceRect(surf.get(), &t, tailC);
        // Feet alternate height per frame to fake a walk cycle.
        const int lift = (f % 2 == 0) ? 0 : 3;
        SDL_Rect l{ox + frameW / 4, frameH / 8 + bodyH, frameW / 6, frameH / 4 - lift};
        SDL_Rect r{ox + frameW / 2 + frameW / 12, frameH / 8 + bodyH, frameW / 6,
                   frameH / 4 - (3 - lift)};
        SDL_FillSurfaceRect(surf.get(), &l, footC);
        SDL_FillSurfaceRect(surf.get(), &r, footC);
        // Frames 4+ are attack frames: a pale blade arm that reaches further
        // on each frame of a 3-frame swing.
        if (f >= 4) {
            SDL_Rect arm{ox + frameW * 5 / 8, frameH * 3 / 8, 4 + (f % 3) * 3, 4};
            SDL_FillSurfaceRect(surf.get(), &arm, bladeC);
        }
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_.get(), surf.get());
    if (!tex)
        fail("SDL_CreateTextureFromSurface failed");
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    return SpriteSheet{Texture(tex),
                       frameW,
                       frameH,
                       {0.f, 0.f, static_cast<float>(frameW), static_cast<float>(frameH)}};
}

void Renderer::drawSprite(const SpriteSheet& sheet, int frame, float wx, float wy, bool flipX,
                          const Camera& cam, float scaleX, float scaleY, Uint8 alpha) {
    const int cols = sheet.columns();
    if (cols <= 0)
        return;
    const SDL_FRect src{static_cast<float>((frame % cols) * sheet.frameW),
                        static_cast<float>((frame / cols) * sheet.frameH),
                        static_cast<float>(sheet.frameW), static_cast<float>(sheet.frameH)};
    const float fw = static_cast<float>(sheet.frameW);
    const float fh = static_cast<float>(sheet.frameH);
    const float dw = std::round(fw * scaleX);
    const float dh = std::round(fh * scaleY);
    const SDL_FPoint p = cam.toScreen(wx + (fw - dw) * 0.5f, wy + (fh - dh));
    const SDL_FRect dst{p.x, p.y, dw, dh};
    SDL_SetTextureAlphaMod(sheet.texture.get(), alpha); // always set: the sheet is shared
    SDL_RenderTextureRotated(renderer_.get(), sheet.texture.get(), &src, &dst, 0.0, nullptr,
                             flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void Renderer::drawImage(const Texture& tex, const SDL_FRect& dst, SDL_Color tint) {
    SDL_Texture* t = tex.get();
    if (!t)
        return;
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(t, tint.a);
    SDL_RenderTexture(renderer_.get(), t, nullptr, &dst);
}

void Renderer::fillGradient(const SDL_FRect& r, SDL_Color c0, SDL_Color c1, bool horizontal) {
    const auto fc = [](SDL_Color c) {
        return SDL_FColor{c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
    };
    const SDL_FColor a = fc(c0);
    const SDL_FColor b = fc(c1);
    const SDL_Vertex v[4] = {
        {{r.x, r.y}, a, {0.f, 0.f}},
        {{r.x + r.w, r.y}, horizontal ? b : a, {0.f, 0.f}},
        {{r.x + r.w, r.y + r.h}, b, {0.f, 0.f}},
        {{r.x, r.y + r.h}, horizontal ? a : b, {0.f, 0.f}},
    };
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer_.get(), nullptr, v, 4, idx, 6);
}

Texture Renderer::createRadialLight() {
    constexpr int kSize = 64;
    std::unique_ptr<SDL_Surface, SdlDeleter> surf(
        SDL_CreateSurface(kSize, kSize, SDL_PIXELFORMAT_RGBA32));
    if (!surf)
        fail("SDL_CreateSurface failed");
    for (int y = 0; y < kSize; ++y) {
        auto* row = static_cast<Uint8*>(surf->pixels) + y * surf->pitch;
        for (int x = 0; x < kSize; ++x) {
            const float dx = (x + 0.5f) / (kSize / 2) - 1.f, dy = (y + 0.5f) / (kSize / 2) - 1.f;
            const float fall = std::max(0.f, 1.f - std::sqrt(dx * dx + dy * dy));
            row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = 255;
            // Bright over the middle, then a soft edge.
            row[x * 4 + 3] = static_cast<Uint8>(255.f * std::min(1.f, fall * 1.6f));
        }
    }
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_.get(), surf.get());
    if (!tex)
        fail("SDL_CreateTextureFromSurface failed");
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
    return Texture(tex);
}

Texture Renderer::createLightMap(int w, int h) {
    SDL_Texture* tex = SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_RGBA32,
                                         SDL_TEXTUREACCESS_TARGET, w, h);
    if (!tex)
        fail("SDL_CreateTexture failed");
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_MOD);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    return Texture(tex);
}

void Renderer::fillLightMap(const Texture& map, SDL_Color ambient,
                            const std::function<void()>& lights) {
    SDL_Texture* previous = SDL_GetRenderTarget(renderer_.get()); // screenshots use one
    if (!SDL_SetRenderTarget(renderer_.get(), map.get()))
        fail("SDL_SetRenderTarget failed");
    SDL_SetRenderDrawColor(renderer_.get(), ambient.r, ambient.g, ambient.b, 255);
    SDL_RenderClear(renderer_.get());
    lights();
    SDL_SetRenderTarget(renderer_.get(), previous);
}

void Renderer::drawRegion(const Texture& tex, const SDL_FRect& src, const SDL_FRect& dst,
                          Uint8 alpha) {
    SDL_SetTextureAlphaMod(tex.get(), alpha);
    SDL_RenderTexture(renderer_.get(), tex.get(), &src, &dst);
}

void Renderer::fillPolygon(std::span<const SDL_FPoint> points, SDL_Color c, const Camera& cam) {
    if (points.size() < 3)
        return;
    const SDL_FColor color{c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;
    for (const SDL_FPoint& p : points)
        vertices.push_back({cam.toScreen(p.x, p.y), color, {0.f, 0.f}});
    for (int i = 2; i < static_cast<int>(points.size()); ++i)
        indices.insert(indices.end(), {0, i - 1, i});
    SDL_RenderGeometry(renderer_.get(), nullptr, vertices.data(),
                       static_cast<int>(vertices.size()), indices.data(),
                       static_cast<int>(indices.size()));
}

void Renderer::setSpriteTint(const SpriteSheet& sheet, SDL_Color c) {
    if (sheet.texture)
        SDL_SetTextureColorMod(sheet.texture.get(), c.r, c.g, c.b);
}

void Renderer::fillRect(const SDL_FRect& r, SDL_Color c, const Camera& cam) {
    const SDL_FPoint p = cam.toScreen(r.x, r.y);
    const SDL_FRect dst{p.x, p.y, r.w, r.h};
    SDL_SetRenderDrawColor(renderer_.get(), c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(renderer_.get(), &dst);
}

void Renderer::strokeRect(const SDL_FRect& r, SDL_Color c, const Camera& cam) {
    const SDL_FPoint p = cam.toScreen(r.x, r.y);
    const SDL_FRect dst{p.x, p.y, r.w, r.h};
    SDL_SetRenderDrawColor(renderer_.get(), c.r, c.g, c.b, c.a);
    SDL_RenderRect(renderer_.get(), &dst);
}

void Renderer::drawDebugText(float x, float y, const std::string& text, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer_.get(), color.r, color.g, color.b, color.a);
    SDL_RenderDebugText(renderer_.get(), x, y, text.c_str());
}

void Renderer::drawLabel(float x, float y, const std::string& text) {
    const SDL_FRect plate{x - 3.f, y - 2.f, static_cast<float>(text.size() * 8) + 6.f, 12.f};
    SDL_SetRenderDrawColor(renderer_.get(), 245, 235, 210, 215);
    SDL_RenderFillRect(renderer_.get(), &plate);
    drawDebugText(x, y, text);
}

} // namespace pp