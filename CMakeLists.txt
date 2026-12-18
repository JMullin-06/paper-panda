cmake_minimum_required(VERSION 3.24)
project(PaperPanda LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL3 QUIET)
if(NOT SDL3_FOUND)
  include(FetchContent)
  FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.8)
  FetchContent_MakeAvailable(SDL3)
endif()

add_executable(paperpanda
  src/main.cpp
  src/core/Game.cpp
  src/input/InputManager.cpp
  src/render/Renderer.cpp)
target_include_directories(paperpanda PRIVATE src)
target_link_libraries(paperpanda PRIVATE SDL3::SDL3)

if(MSVC)
  target_compile_options(paperpanda PRIVATE /W4)
else()
  target_compile_options(paperpanda PRIVATE -Wall -Wextra -Wpedantic)
endif()