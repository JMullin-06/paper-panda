#pragma once
#include "render/Renderer.hpp"

#include <string>

namespace pp::screens {

// Centred lines of the 8x8 font, broken at spaces to fit `columns` characters.
inline void drawWrapped(Renderer& r, float centreX, float y, std::string text, std::size_t columns,
                 SDL_Color color) {
    while (!text.empty()) {
        std::size_t cut = text.size();
        if (cut > columns) {
            cut = text.rfind(' ', columns);
            if (cut == std::string::npos || cut == 0)
                cut = columns;
        }
        const std::string line = text.substr(0, cut);
        r.drawDebugText(centreX - static_cast<float>(line.size()) * 4.f, y, line, color);
        text.erase(0, cut);
        if (!text.empty() && text.front() == ' ')
            text.erase(0, 1);
        y += 11.f;
    }
}

} // namespace pp::screens
