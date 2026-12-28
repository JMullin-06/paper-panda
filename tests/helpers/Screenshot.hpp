#pragma once
// Test-only: renders a frame off screen and writes it as a PNG, for visual review.
#include <SDL3/SDL.h>
#include <filesystem>
#include <functional>

namespace pp::test {

// Calls `draw` with a w x h off-screen target bound on the window's renderer, then writes
// what was drawn to `path`. The target has no letterboxing, so one logical pixel is one
// image pixel. Presenting inside `draw` does nothing. Throws if SDL or the file fails.
void saveScreenshot(SDL_Window* window, int w, int h, const std::function<void()>& draw,
                    const std::filesystem::path& path);

} // namespace pp::test
