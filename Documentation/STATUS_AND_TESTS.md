# Status
Implemented and covered by the automatic tests: four sections, four engines, both ADSRs, glide, legato, Strict SATB, Auto Harmony, chord recognition, arpeggiators, sequencers, phaser, chorus, delay, LUSH BIG, MPE pitch, macros, randomize + locks, morph, 200 presets, state, user presets, MIDI Learn, GUI pages, 50-150 % scaling.

Partial:
* Formant variation between singers is per vocal tract (8), not per singer (16).
* MPE uses the lower zone (master channel 1). MPE pressure and timbre are implemented but only pitch isolation has an automatic test.
* Preset recipes were level-matched and checked by measurement, not by ear.

Not done yet:
* macOS build and AU validation; testing in Logic Pro, or in any commercial DAW on Windows.
* pluginval, installers, code signing, notarisation.

# Tests
| Program | What it does |
|---|---|
| `choralis_tests` | Core suite; `choralis_tests bench` measures CPU |
| `choralis_plugin_test <dir>` | Processor and preset files; writes a PNG of every GUI page |
| `choralis_host_test <plugin>` | Loads the finished VST3/AU through a plugin host at 44.1-192 kHz, saves and reopens |
| `choralis_render <n> out.wav` | Renders factory preset n |
| `choralis_demo <dir>` | Renders the demo pieces |

Windows x64 (GitHub Actions, MSVC, 24 Dec 2026): build succeeded; core tests and VST3 host test passed.

Results on 24 Dec 2026, Linux x64, clang 18: core 18305 checks, 0 failed; plugin test 0 failed; VST3 host test 0 failed.
The local build had JUCE's ALSA, Xrandr, Xinerama, Xcursor, Xinput and Xrender options off because those headers were missing.

CPU, percent of one core of a shared cloud machine (48 kHz, block 256, default sound):

| Voices | Ensemble 1 | Ensemble 4 | Ensemble 16 |
|---|---|---|---|
| 1 | 1.6 | 3.1 | 2.2 |
| 16 | 7.5 | 14.7 | 14.5 |
| 32 | 19.5 | 27.6 | 18.5 |
| 64 | 41.6 | 31.7 | 32.1 |
