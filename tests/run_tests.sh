#!/bin/sh
# Headless test of game logic (state machine, storage, track loading).
# Requires the project to be built first (raylib sources fetched via FetchContent).
set -e
cd "$(dirname "$0")/.."
clang++ -std=c++20 -Wall -Wextra -Isrc -Ibuild/_deps/raylib-src/src \
  tests/test_session.cpp src/gamestate.cpp src/storage.cpp src/track.cpp \
  build/_deps/raylib-build/raylib/libraylib.a -o build/test_session \
  $( [ "$(uname)" = Darwin ] && echo "-framework Cocoa -framework IOKit -framework CoreVideo -framework OpenGL" )
./build/test_session 2>/dev/null | grep -E '^OK|assert'
