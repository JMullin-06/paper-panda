#pragma once
#include <SDL3/SDL.h>

namespace pp {

// One deleter type usable with std::unique_ptr for every SDL handle we own.
struct SdlDeleter {
    void operator()(SDL_Window* w) const {
        SDL_DestroyWindow(w);
    }
    void operator()(SDL_Renderer* r) const {
        SDL_DestroyRenderer(r);
    }
    void operator()(SDL_Texture* t) const {
        SDL_DestroyTexture(t);
    }
    void operator()(SDL_Surface* s) const {
        SDL_DestroySurface(s);
    }
};

} // namespace pp