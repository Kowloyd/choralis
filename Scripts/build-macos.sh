#!/bin/bash
# Universal (Apple Silicon + Intel) VST3, AU and Standalone. Needs Xcode command line tools and CMake.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 "$@"
cmake --build build --config Release --parallel
./build/Release/choralis_tests
if [[ "${INSTALL:-1}" == "1" ]]; then
  A=build/Choralis_artefacts/Release
  mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
  rm -rf ~/Library/Audio/Plug-Ins/VST3/CHORALIS.vst3 ~/Library/Audio/Plug-Ins/Components/CHORALIS.component
  cp -R $A/VST3/CHORALIS.vst3 ~/Library/Audio/Plug-Ins/VST3/
  cp -R $A/AU/CHORALIS.component ~/Library/Audio/Plug-Ins/Components/
  killall -9 AudioComponentRegistrar 2>/dev/null || true
  auval -v aumu Chr1 Chrl
fi
