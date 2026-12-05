cmake_minimum_required(VERSION 3.20)
project(ZeroZombieRoguelike LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(raylib)
add_executable(zero_zombie src/main.cpp)
target_link_libraries(zero_zombie PRIVATE raylib)
if(WIN32)
    target_link_libraries(zero_zombie PRIVATE winmm)
endif()
