#pragma once
#include "core/SdlDeleters.hpp"

#include <memory>

namespace pp {

// Move-only owner of an SDL_Texture. Must be destroyed before its Renderer.
class Texture {
  public:
    Texture() = default;
    explicit Texture(SDL_Texture* tex) : tex_(tex) {
        if (tex_)
            SDL_GetTextureSize(tex_.get(), &w_, &h_);
    }

    SDL_Texture* get() const {
        return tex_.get();
    }
    explicit operator bool() const {
        return tex_ != nullptr;
    }
    float width() const {
        return w_;
    }
    float height() const {
        return h_;
    }

  private:
    std::unique_ptr<SDL_Texture, SdlDeleter> tex_;
    float w_ = 0.f, h_ = 0.f;
};

// A texture split into a uniform grid of frames, indexed left-to-right,
// top-to-bottom.
struct SpriteSheet {
    Texture texture;
    int frameW = 0;
    int frameH = 0;
    SDL_FRect content{}; // the opaque part of frame 0, within the frame

    int columns() const {
        return frameW > 0 ? static_cast<int>(texture.width()) / frameW : 0;
    }
};

} // namespace pp