#pragma once
// How a menu looks, by place. Themes change colours and decoration only: layoutMenu alone
// decides where rows are, so keyboard and mouse behave the same under every theme.
#include "render/Renderer.hpp"

#include <array>
#include <filesystem>

namespace pp {

enum class ThemeId { Plain, Hub, Shop, Colosseum, Shrine, Boat };

struct UiTheme {
    // The defaults are the plain look, used by screens without a place of their own.
    SDL_Color background{235, 225, 200, 255}; // behind a page with no art
    SDL_Color paper{245, 235, 210, 255};
    SDL_Color frame{60, 45, 35, 255}; // borders and the rule under the title
    SDL_Color trim{0, 0, 0, 0};       // an inner line; clear for none
    SDL_Color title{40, 30, 20, 255};
    SDL_Color text{40, 30, 20, 255};
    SDL_Color dimText{150, 140, 130, 255};
    SDL_Color selected{250, 225, 150, 255};
    SDL_Color pressed{225, 175, 90, 255};
    SDL_Color locked{215, 207, 190, 255}; // the cursor resting on a row you can't use
    SDL_Color wash{20, 15, 10, 150};      // over the game, behind a panel

    // Written by tools/make_menu_art.py; all empty for the plain look.
    Texture page;  // 640x360, behind a full-screen menu
    Texture crest; // sits on top of a panel
    Texture side;  // one pillar, drawn at both sides of a panel
};

class UiThemes {
  public:
    // Loads <dir>/<name>_{page,crest,side}.png for every place. Throws if one is missing.
    UiThemes(Renderer& renderer, const std::filesystem::path& dir);
    const UiTheme& get(ThemeId id) const {
        return themes_[static_cast<std::size_t>(id)];
    }

  private:
    std::array<UiTheme, 6> themes_;
};

} // namespace pp
