#pragma once
// The standing panda shown in the inventory and the Item Shop.
#include "render/Renderer.hpp"

namespace pp::screens {

inline constexpr float kPreviewScale = 2.f;

// Where to hand drawSprite the sheet so the panda's visible pixels (not its frame, which has
// uneven empty margins) sit in the middle of `box`.
SDL_FPoint previewOrigin(const SpriteSheet& sheet, const SDL_FRect& box,
                         float scale = kPreviewScale);
// Draws it wearing `tint`. The sheet keeps that tint, so the caller restores the worn one.
void drawPandaPreview(Renderer& r, const SpriteSheet& sheet, const SDL_FRect& box, SDL_Color tint);

} // namespace pp::screens
