#!/bin/bash
# sudo apt install build-essential cmake ninja-build libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxcomposite-dev libxrender-dev libfreetype-dev libfontconfig1-dev
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build
./build/choralis_tests
