# Paper Panda test suite. Enabled with -DBUILD_TESTING=ON (see docs/TESTING.md).
#
# Layout -> executable -> CTest label:
#   tests/unit/**         pp_unit_tests         label "unit"         (no SDL window, no game loop)
#   tests/integration/**  pp_integration_tests  label "integration"  (headless SDL: dummy video + software renderer)
#   tests/system/**       pp_system_tests       label "system"
# Adding a test: drop a *Test.cpp into the matching folder. Sources are globbed with
# CONFIGURE_DEPENDS, so re-running the build picks new files up automatically.

include(FetchContent)
include(GoogleTest)

# GoogleTest + GoogleMock, pinned to a release tag for reproducible builds.
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googletest)

# Shared helpers (temp dirs, asset paths, JSON writers). Test-only; never linked into the game.
add_library(pp_test_support STATIC helpers/TestSupport.cpp helpers/Headless.cpp
  helpers/Screenshot.cpp)
target_include_directories(pp_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/helpers ${CMAKE_CURRENT_SOURCE_DIR}/mocks)
# Screenshot tests read their PNGs back with the game's stb_image.
target_include_directories(pp_test_support SYSTEM PUBLIC ${STB_DIR})
target_compile_definitions(pp_test_support PUBLIC
  PP_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
  PP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
target_link_libraries(pp_test_support PUBLIC paperpanda_core GTest::gtest GTest::gmock)

# Every test process runs headless: no window, no audio device, software rendering.
set(PP_TEST_ENV "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;SDL_RENDER_DRIVER=software")

# pp_add_test_suite(<name> <label> [LIBS ...])  - globs tests/<name>/**/*.cpp
function(pp_add_test_suite name label)
  cmake_parse_arguments(ARG "" "" "LIBS" ${ARGN})
  file(GLOB_RECURSE srcs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${name}/*.cpp)
  if(NOT srcs)
    return()
  endif()
  set(target pp_${name}_tests)
  add_executable(${target} ${srcs})
  target_link_libraries(${target} PRIVATE pp_test_support GTest::gtest_main ${ARG_LIBS})
  if(NOT MSVC)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  gtest_discover_tests(${target}
    TEST_PREFIX "${label}."
    PROPERTIES LABELS "${label}" ENVIRONMENT "${PP_TEST_ENV}"
    DISCOVERY_TIMEOUT 60)
endfunction()

pp_add_test_suite(unit unit)
pp_add_test_suite(integration integration)
pp_add_test_suite(system system)
