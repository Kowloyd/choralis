# CHORALIS
Cinematic formant choir synthesizer. C++20, JUCE 9 (pinned to 9.0.7). VST3, AU, Standalone.

All DSP, harmony, sequencing and preset code is in `Source/Core`: plain C++20 with no framework and no libraries.
`Source/Plugin` and `Source/GUI` connect it to JUCE.

![CHORALIS main page](Documentation/images/main.png)

## Get the Windows plugin without installing a compiler
Every push builds it: open **Actions > Windows build**, choose the newest run, and download **CHORALIS-Windows-x64**.
macOS and Linux are built only on request: **Actions > macOS and Linux build > Run workflow**.

## Build locally
| System | Needs | Command |
|---|---|---|
| macOS (Apple Silicon + Intel) | Xcode, CMake 3.22+ | `Scripts/build-macos.sh` (also installs and runs `auval`) |
| Windows x64 | Visual Studio 2022 C++, CMake | `Scripts\build-windows.bat` |
| Linux x64 | packages listed in the script | `Scripts/build-linux.sh` |

JUCE is downloaded automatically. Use your own copy with `-DJUCE_PATH=/path/to/JUCE`.
Core only, no JUCE: `cmake -B build -DCHORALIS_BUILD_PLUGIN=OFF`.

## Install
| | macOS | Windows |
|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3` | `C:\Program Files\Common Files\VST3` |
| AU | `~/Library/Audio/Plug-Ins/Components` | - |

Builds are not notarised. If macOS blocks a downloaded copy: `xattr -dr com.apple.quarantine <plugin>`.
Logic Pro: the plugin appears under AU Instruments > Choralis Audio.

## Use
* Play chords: every note goes to one section. Set **Harmony** to Auto Harmony to get four voices from one key.
* Right-click a control: MIDI Learn, modulation source, Randomize lock, reset. Shift-drag is fine adjustment.
* Morph: store sounds in A-D, then move the two Morph knobs.
* User presets: macOS `~/Library/Audio/Presets/CHORALIS`, Windows `%APPDATA%\CHORALIS\Presets`.

See `Documentation/` for architecture, parameters, status and tests.
