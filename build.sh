#!/bin/bash
# Linux test derlemesi
set -e
mkdir -p build
FLAGS="-std=c++17 -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -Isrc -Ivendor -D_FILE_OFFSET_BITS=64"
g++ $FLAGS src/json.cpp src/data.cpp src/state.cpp src/sim.cpp src/font.cpp \
    src/image.cpp src/audio.cpp src/scene.cpp src/game.cpp src/fileio.cpp src/platform_test.cpp src/main.cpp \
    -o build/cayocagi_test -pthread
echo "derlendi: build/cayocagi_test"
