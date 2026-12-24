@echo off
rem VST3 and Standalone, x64. Needs Visual Studio 2022 (Desktop C++) and CMake.
cd /d "%~dp0.."
cmake -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release --parallel || exit /b 1
build\Release\choralis_tests.exe || exit /b 1
echo Copy build\Choralis_artefacts\Release\VST3\CHORALIS.vst3 to "C:\Program Files\Common Files\VST3"
