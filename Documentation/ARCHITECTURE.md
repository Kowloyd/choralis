# Architecture
```
MIDI > HarmonyEngine (ChordRecognition, SATBVoiceAllocator) > SectionPerformer x4 (Arp, Sequencer16) > VocalSection x4
VocalSection: 16 VocalVoice > texture > drive > phaser > chorus > pan/width/volume > dry + reverb send + delay send
Master: DelayDSP and LushBigReverbDSP (parallel / either order) > DC blocker > limiter
```
| Folder | Responsibility |
|---|---|
| Core/Params | Declarative parameter table (`*.def`). IDs are stable and shared by host, presets and modulation |
| Core/Engines | Glottal source + 6-region resonator bank, additive, granular texture, vowel / articulation / character data |
| Core/Voice | One voice: envelopes, glide, legato, singers, breath, filter. One section: allocation, stealing, effects |
| Core/Harmony | Chord recognition, dynamic-programming SATB allocation, four-part voicing search |
| Core/Performance | Step clock (function of musical position, so it cannot drift), arpeggiator, sequencer |
| Core/Modulation | Animator, Evolution, 64-slot modulation matrix used by the macros |
| Core/Presets | Text format, 200 recipes, randomizer, morphing |
| Plugin, GUI | JUCE processor, parameters, preset files, editor |

## Decisions
* **Ensemble** singers share up to eight vocal tracts per voice (four for ensembles of 4 or fewer). Each singer has its own oscillator, pitch drift, jitter, wandering vibrato, scoop, onset and level. Each tract has its own formant positions, levels and brightness. At most 192 singers sound at once. Above that every voice gets fewer singers, and they fade rather than cut.
* **Legato** has two forms. Portamento off: a crossfade between two voices that share the same singers, so there is no slide and no new accent. Portamento on: one voice slides to the new pitch. Glide, or a glide step in the sequencer, always slides. Legato Curve, Pitch Transition and Portamento Amount act only when sliding.
* **Texture** granulates the section's own live signal, recorded into a 3-second ring.
* **Control rate** is 32 samples at 44.1/48 kHz, split at every MIDI and step event, so notes are sample-accurate.
* **Real-time**: `process()` never allocates, locks or touches files (the test suite counts heap calls). Parameter writes from MIDI Learn and Morph happen on the message thread at 60 Hz.
* **Platform code** is limited to `DSP/Simd.h` (SSE2, NEON, scalar) and the denormal guard. Accelerate is not used.
* Sequencer steps are saved and preset-able but not host-automatable, to keep automation lists usable.
* Morphing interpolates continuous values; switches follow the nearest corner.

## Sequencer lanes
Each section has 16 steps with on/off, pitch, velocity, gate, probability, glide, accent, tie, order, vowel, breath, dynamics and brightness.
Vowel, breath, dynamics and brightness act only when their Lane Amount is above zero. With Play Notes off, held notes keep sounding and only these four lanes act.
