#include "ui/UiTheme.hpp"

#include <string>

namespace pp {

UiThemes::UiThemes(Renderer& renderer, const std::filesystem::path& dir) {
    const auto set = [&](ThemeId id, const std::string& name, UiTheme theme) {
        const auto load = [&](const char* part) {
            return renderer.loadImage((dir / (name + "_" + part + ".png")).string());
        };
        theme.page = load("page");
        theme.crest = load("crest");
        theme.side = load("side");
        themes_[static_cast<std::size_t>(id)] = std::move(theme);
    };

    UiTheme hub; // the town: parchment, warm brick and lantern gold
    hub.paper = {246, 234, 204, 255};
    hub.frame = {104, 62, 44, 255};
    hub.trim = {190, 132, 92, 255};
    hub.title = {122, 56, 36, 255};
    set(ThemeId::Hub, "hub", std::move(hub));

    UiTheme shop; // cream and awning red
    shop.paper = {250, 240, 214, 255};
    shop.frame = {92, 54, 30, 255};
    shop.trim = {184, 62, 54, 255};
    shop.title = {160, 44, 40, 255};
    shop.selected = {248, 214, 116, 255};
    shop.pressed = {222, 168, 70, 255};
    set(ThemeId::Shop, "shop", std::move(shop));

    UiTheme colosseum; // pale sandstone, crimson and gold
    colosseum.paper = {232, 214, 176, 255};
    colosseum.frame = {118, 90, 64, 255};
    colosseum.trim = {196, 150, 62, 255};
    colosseum.title = {132, 30, 30, 255};
    colosseum.dimText = {140, 120, 96, 255};
    colosseum.selected = {248, 204, 96, 255};
    colosseum.pressed = {218, 160, 62, 255};
    set(ThemeId::Colosseum, "colosseum", std::move(colosseum));

    UiTheme shrine; // night violet and rune light
    shrine.paper = {34, 28, 68, 255};
    shrine.frame = {150, 116, 236, 255};
    shrine.trim = {92, 148, 232, 255};
    shrine.title = {196, 168, 255, 255};
    shrine.text = {236, 230, 255, 255};
    shrine.dimText = {150, 140, 190, 255};
    shrine.selected = {94, 66, 168, 255};
    shrine.pressed = {70, 48, 134, 255};
    shrine.locked = {58, 52, 92, 255};
    shrine.wash = {14, 6, 42, 160};
    set(ThemeId::Shrine, "shrine", std::move(shrine));

    UiTheme boat; // sailcloth, sea blue and rope
    boat.paper = {236, 240, 228, 255};
    boat.frame = {48, 74, 96, 255};
    boat.trim = {196, 164, 108, 255};
    boat.title = {30, 72, 104, 255};
    boat.selected = {250, 214, 122, 255};
    boat.pressed = {222, 170, 80, 255};
    set(ThemeId::Boat, "boat", std::move(boat));
}

} // namespace pp
