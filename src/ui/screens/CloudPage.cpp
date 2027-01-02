#include "ui/screens/CloudPage.hpp"
#include "ui/screens/WrappedText.hpp"

namespace pp::screens {

std::vector<SDL_FRect> cloudButtonRects(std::size_t count) {
    std::vector<SDL_FRect> out;
    for (std::size_t i = 0; i < count; ++i)
        out.push_back({200.f, 250.f + 36.f * static_cast<float>(i), 240.f, 26.f});
    return out;
}

void renderCloudPage(Renderer& r, const Texture& background, const CloudPage& page, int selected) {
    constexpr SDL_Color ink{44, 36, 32, 255}, paper{245, 234, 210, 255}, green{62, 104, 62, 255};
    r.drawImage(background, {0.f, 0.f, 640.f, 360.f});
    drawWrapped(r, 320.f, 100.f, page.title, 30, ink);
    drawWrapped(r, 320.f, 132.f, page.message, 30, ink);
    const auto rects = cloudButtonRects(page.buttons.size());
    for (std::size_t i = 0; i < rects.size(); ++i) {
        const bool here = static_cast<int>(i) == selected;
        const SDL_Color fill = here ? green : ink;
        r.fillGradient(rects[i], fill, fill, false);
        drawWrapped(r, 320.f, rects[i].y + 9.f, (here ? "> " : "") + page.buttons[i] + (here ? " <" : ""), 28,
                    paper);
    }
}

} // namespace pp::screens
