cmake_minimum_required(VERSION 3.16)
project(racing_game CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# raylib via FetchContent (fetched automatically, no manual install needed)
# ---------------------------------------------------------------------------
include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(USE_GLFW Wayland OFF CACHE BOOL "" FORCE) # GLFW: prefer X11 on Linux; harmless elsewhere

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

# ---------------------------------------------------------------------------
# Game executable
# ---------------------------------------------------------------------------
add_executable(racing
    src/main.cpp
    src/physics.cpp
    src/car.cpp
    src/track.cpp
    src/input.cpp
    src/camera.cpp
    src/hud.cpp
    src/gamestate.cpp
    src/storage.cpp
)
target_link_libraries(racing PRIVATE raylib)

if(MSVC)
    target_compile_options(racing PRIVATE /W4)
else()
    target_compile_options(racing PRIVATE -Wall -Wextra)
endif()

# Copy data files next to the executable so the game finds them when launched
# from the build directory.
add_custom_command(TARGET racing POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:racing>/assets
)