// Every test process runs headless: no window, no audio device, software rendering.
//
// Set here, before main(), rather than through CTest's ENVIRONMENT property: a list passed
// through gtest_discover_tests is split by older CMake (3.31 on the CI runners), which kept
// only the video driver. Audio then opened the real ALSA backend, and LeakSanitizer failed
// every system test. Compiled into each test executable (a static library would drop it).
#include <SDL3/SDL_stdinc.h>

namespace {

[[maybe_unused]] const bool kHeadless = [] {
    SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    SDL_setenv_unsafe("SDL_RENDER_DRIVER", "software", 1);
    return true;
}();

} // namespace
