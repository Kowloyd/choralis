// Turns raw MIDI key events into per-section choir notes (Strict SATB / Auto Harmony SATB).
#pragma once
#include "../Voice/SectionContext.h"
#include "ChordRecognition.h"
#include "SATBVoiceAllocator.h"
namespace choralis {
struct ChoirNote { int out = 60, key = 60, ch = 1, sec = 0; float vel = 0.8f; bool generated = false; double start = 0; };
class HarmonyEngine {
public:
    static constexpr int kMax = 64;
    void reset() { nKeys = nOut = 0; prev = { -1, -1, -1, -1 }; chord = {}; lastRoot = -1; }
    void keyOn (int key, int ch, float vel, double now, const float* g, const float* const* sec);
    void keyOff (int key, int ch, double now, const float* g, const float* const* sec);
    void refresh (double now, const float* g, const float* const* sec);      // configuration changed
    void clearKeys() { nKeys = 0; nOut = 0; }
    int count() const { return nOut; } const ChoirNote& note (int i) const { return out[i]; }
    int keys() const { return nKeys; }
    const ChordInfo& currentChord() const { return chord; }
private:
    struct Key { int note, ch; float vel; double t; } keysHeld[kMax]; int nKeys = 0;
    ChoirNote out[kMax]; int nOut = 0; std::array<int, 4> prev { -1, -1, -1, -1 }; ChordInfo chord; int lastRoot = -1;
    void rebuild (double now, const float* g, const float* const* sec);
    void harmonise (double now, const float* g, const AllocConfig& cfg);
    uint16_t impliedChord (int key, const float* g);
};
}
