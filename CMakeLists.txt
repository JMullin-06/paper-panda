
cmake_minimum_required(VERSION 3.24)
project(PaperPanda LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# --- Platform ---
# Web builds are the same project configured through Emscripten (emcmake).
# PP_REQUIRE_EMSCRIPTEN is set by the web presets, so forgetting emcmake fails
# loudly instead of quietly producing a native build in the web build folder.
if(PP_REQUIRE_EMSCRIPTEN AND NOT EMSCRIPTEN)
  message(FATAL_ERROR
    "This is a web preset. Run it through Emscripten:\n"
    "  emcmake cmake --preset <web-debug|web-release>\n"
    "If this folder was already configured without emcmake, delete it first.")
endif()

if(EMSCRIPTEN)
  # Included before any target so compile flags reach the dependencies too.
  include(cmake/Web.cmake)
endif()

# --- Sanitizers ---
set(PP_SANITIZERS "" CACHE STRING "Semicolon-separated sanitizers: address;undefined;thread")

if(PP_SANITIZERS AND NOT MSVC)
  string(REPLACE ";" "," _pp_san "${PP_SANITIZERS}")

  # Apply sanitizers only to Paper Panda and its consumers.
  # Avoid instrumenting third-party dependencies such as SDL3 and Box2D.
  add_library(pp_sanitizers INTERFACE)

  target_compile_options(pp_sanitizers INTERFACE
    -fsanitize=${_pp_san}
    -fno-omit-frame-pointer
    -fno-sanitize-recover=all
  )

  target_link_options(pp_sanitizers INTERFACE
    -fsanitize=${_pp_san}
  )
endif()

# --- Coverage ---
option(PP_COVERAGE "Instrument paperpanda_core for gcov/gcovr coverage" OFF)

# --- SDL3 ---
# Web builds always use the pinned release, never an SDL3 found on the system.
if(NOT EMSCRIPTEN)
  find_package(SDL3 QUIET)
endif()
if(NOT SDL3_FOUND)
  FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.8
  )
  FetchContent_MakeAvailable(SDL3)
endif()

# --- Box2D v3 (C API) ---
set(BOX2D_SAMPLES    OFF CACHE BOOL "" FORCE)
set(BOX2D_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BOX2D_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(BOX2D_DOCS       OFF CACHE BOOL "" FORCE)

FetchContent_Declare(box2d
  GIT_REPOSITORY https://github.com/erincatto/box2d.git
  GIT_TAG v3.1.1  # 3.1.0 does not configure under Emscripten
)

FetchContent_MakeAvailable(box2d)

# --- nlohmann/json (header-only) ---
set(JSON_BuildTests OFF CACHE INTERNAL "")

FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(json)

# --- stb_image (single header). Downloaded once; commit it to vendor it. ---
set(STB_DIR ${CMAKE_SOURCE_DIR}/third_party/stb)

if(NOT EXISTS ${STB_DIR}/stb_image.h)
  message(STATUS "Downloading stb_image.h")

  file(DOWNLOAD
    https://raw.githubusercontent.com/nothings/stb/master/stb_image.h
    ${STB_DIR}/stb_image.h
    STATUS stb_status
  )

  list(GET stb_status 0 stb_code)

  if(NOT stb_code EQUAL 0)
    file(REMOVE ${STB_DIR}/stb_image.h)
    message(FATAL_ERROR "Could not download stb_image.h. Place it in third_party/stb/ manually.")
  endif()
endif()

# --- Core game library ---
# All game code lives in a static library so the executable and the test
# binaries link exactly the same objects. main.cpp is the only exe-only file.

add_library(paperpanda_core STATIC
  src/core/Game.cpp
  src/input/InputManager.cpp
  src/input/AttackInput.cpp
  src/gameplay/WeaponInventory.cpp
  src/render/Renderer.cpp
  src/render/AnimationSet.cpp
  src/render/Particles.cpp
  src/physics/PhysicsWorld.cpp
  src/gameplay/Player.cpp
  src/gameplay/SwordConfig.cpp
  src/gameplay/AbilityPickup.cpp
  src/gameplay/MapPiecePickup.cpp
  src/gameplay/TrainingDummy.cpp
  src/world/TiledMap.cpp
  src/world/Hint.cpp
  src/world/WorldDatabase.cpp
  src/world/Level.cpp
  src/world/LevelSession.cpp
  src/world/LevelProps.cpp
  src/render/CombatFx.cpp
  src/gameplay/EnemyDef.cpp
  src/gameplay/Enemy.cpp
  src/gameplay/EnemyArt.cpp
  src/ui/Hud.cpp
  src/gameplay/BoomerangConfig.cpp
  src/gameplay/Boomerang.cpp
  src/gameplay/Checkpoint.cpp
  src/progress/ProgressState.cpp
  src/gameplay/Coin.cpp
  src/ui/Menu.cpp
  src/ui/UiTheme.cpp
  src/ui/SelectMenus.cpp
  src/ui/screens/InventoryScreen.cpp
  src/ui/screens/ShopScreen.cpp
  src/ui/screens/AccountScreen.cpp
  src/ui/screens/CloudPage.cpp
  src/account/CloudSync.cpp
  src/ui/screens/TabbedList.cpp
  src/ui/screens/PandaPreview.cpp
  src/ui/screens/ScreenText.cpp
  src/ui/screens/PauseScreen.cpp
  src/ui/screens/PlaceScreens.cpp
  src/ui/screens/MapScreen.cpp
  src/ui/screens/LevelSelectScreen.cpp
  src/ui/screens/SettingsScreens.cpp
  src/ui/Navigator.cpp
  src/hub/TopDownWalker.cpp
  src/hub/HubSession.cpp
  src/hub/Interaction.cpp
  src/hub/TimeOfDay.cpp
  src/gameplay/BossDef.cpp
  src/gameplay/Boss.cpp
  src/gameplay/Projectile.cpp
  src/gameplay/Platform.cpp
  src/gameplay/Breakable.cpp
  src/save/SaveFile.cpp
  src/audio/AudioManager.cpp
  src/render/Theme.cpp
  src/render/Backdrop.cpp
  src/progress/Items.cpp
  src/gameplay/Collectible.cpp
  third_party/stb/stb_image.cpp
)

# Exactly one platform layer (main loop, what the player may do).
if(EMSCRIPTEN)
  target_sources(paperpanda_core PRIVATE src/platform/PlatformWeb.cpp)
  if(PP_ACCOUNTS)
    # Only this file differs between the two builds.
    set_source_files_properties(src/platform/PlatformWeb.cpp PROPERTIES COMPILE_DEFINITIONS PP_ACCOUNTS)
  endif()
else()
  target_sources(paperpanda_core PRIVATE src/platform/PlatformNative.cpp)
endif()

# Third-party code: don't hold it to a strict warning level.
if(MSVC)
  set_source_files_properties(
    third_party/stb/stb_image.cpp
    PROPERTIES COMPILE_OPTIONS "/w"
  )
else()
  set_source_files_properties(
    third_party/stb/stb_image.cpp
    PROPERTIES COMPILE_OPTIONS "-w"
  )
endif()

target_include_directories(paperpanda_core PUBLIC src)
target_include_directories(paperpanda_core SYSTEM PRIVATE ${STB_DIR})
# Developer shortcuts (F1-F7) exist only in Debug builds. PUBLIC so that tests can check both cases.
target_compile_definitions(paperpanda_core PUBLIC $<$<CONFIG:Debug>:PP_DEV_TOOLS>)

target_link_libraries(paperpanda_core PUBLIC
  SDL3::SDL3
  box2d
  nlohmann_json::nlohmann_json
)

# Apply sanitizer compile and link flags to the game library
# and propagate them to executables and tests linking against it.
if(TARGET pp_sanitizers)
  target_link_libraries(paperpanda_core PUBLIC pp_sanitizers)
endif()

# --- Coverage ---
if(PP_COVERAGE AND NOT MSVC)
  target_compile_options(paperpanda_core PUBLIC
    --coverage
    -O0
    -g
  )

  target_link_options(paperpanda_core PUBLIC
    --coverage
  )
endif()

# --- Game executable ---
add_executable(paperpanda src/main.cpp)
target_link_libraries(paperpanda PRIVATE paperpanda_core)
if(EMSCRIPTEN)
  pp_configure_web_executable(paperpanda)
endif()

# --- Compiler warnings ---
if(MSVC)
  target_compile_options(paperpanda_core PRIVATE /W4)
  target_compile_options(paperpanda PRIVATE /W4)
else()
  target_compile_options(paperpanda_core PRIVATE
    -Wall
    -Wextra
    -Wpedantic
  )

  target_compile_options(paperpanda PRIVATE
    -Wall
    -Wextra
    -Wpedantic
  )
endif()

# --- Tests (opt-in: -DBUILD_TESTING=ON). Normal builds fetch no test dependencies. ---
option(BUILD_TESTING "Build the Paper Panda test suite" OFF)

include(CTest)

if(BUILD_TESTING AND EMSCRIPTEN)
  message(FATAL_ERROR "The test suites are native only. Configure web builds with -DBUILD_TESTING=OFF.")
endif()

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
