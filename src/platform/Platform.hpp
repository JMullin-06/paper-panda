#pragma once
// What differs between the desktop game and the browser build. CMake compiles exactly one of
// PlatformNative.cpp or PlatformWeb.cpp, so game code needs no platform #ifdefs.
namespace pp::platform {

// Whether the player can close the game from inside it. A web page cannot close itself.
bool canQuit();

// Creates the game and runs its frames; main() returns the result. On the desktop this returns
// when the player quits. In the browser it returns at once and the frames carry on afterwards.
int runGame();

} // namespace pp::platform
