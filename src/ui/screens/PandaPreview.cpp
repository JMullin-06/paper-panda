#include "ui/screens/PandaPreview.hpp"

#include <cmath>

namespace pp::screens {

SDL_FPoint previewOrigin(const SpriteSheet& sheet, const SDL_FRect& box, float scale) {
    const float fw = static_cast<float>(sheet.frameW), fh = static_cast<float>(sheet.frameH);
    const SDL_FRect& c = sheet.content;
    // drawSprite scales about the bottom centre of the frame.
    return {
        std::round(box.x + box.w * 0.5f - (c.x + c.w * 0.5f) * scale - (fw - fw * scale) * 0.5f),
        std::round(box.y + box.h * 0.5f - (c.y + c.h * 0.5f) * scale - (fh - fh * scale))};
}

void drawPandaPreview(Renderer& r, const SpriteSheet& sheet, const SDL_FRect& box, SDL_Color tint) {
    r.setSpriteTint(sheet, tint);
    const Camera screen{640.f, 360.f};
    const SDL_FPoint at = previewOrigin(sheet, box);
    r.drawSprite(sheet, 0, at.x, at.y, false, screen, kPreviewScale, kPreviewScale);
}

} // namespace pp::screens
