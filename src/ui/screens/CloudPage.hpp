#pragma once
#include <SDL3/SDL_rect.h>
#include <string>
#include <vector>

namespace pp {
class Renderer;
class Texture;
} // namespace pp

// The pages between logging in and playing that are about the save: one card, a message and up
// to two buttons, stacked.
namespace pp::screens {

struct CloudPage {
    std::string title, message;
    std::vector<std::string> buttons;
};

std::vector<SDL_FRect> cloudButtonRects(std::size_t count);
void renderCloudPage(Renderer& r, const Texture& background, const CloudPage& page, int selected);

} // namespace pp::screens
