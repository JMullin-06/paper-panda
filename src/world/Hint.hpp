#pragma once
#include <SDL3/SDL.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace pp {

// A rectangle in a level that shows a short teaching message while the player stands in it
// (Tiled class "Hint", string property "text"; "\n" starts a new line).
struct Hint {
    int id = 0;
    SDL_FRect rect{};
    std::string text;  // raw; may contain {action} tokens, see expandHintText
};

// Replaces each {actionId} token (ids as in kActionIds, e.g. "{sprint}") with whatever
// `resolve` returns. Unknown tokens and unmatched braces are left as written, so a typo in a
// map is visible on screen instead of silently disappearing.
std::string expandHintText(std::string_view text,
                           const std::function<std::optional<std::string>(std::string_view)>& resolve);

}  // namespace pp
