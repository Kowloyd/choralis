#pragma once
#include "../Effects/SectionEffects.h"
#include "../Engines/CinematicTextureEngine.h"
#include "VocalVoice.h"
namespace choralis {
// A complete choir section: 16 voices, texture engine, phaser, chorus, mixer strip.
class VocalSection {
public:
    void prepare (double sr, int index);
    void reset();
    void noteOn (const NoteSpec&, const SectionContext&);
    void noteOff (int note);
    void allNotesOff() { for (auto& v : voices) v.release(); }
    void kill() { for (auto& v : voices) v.kill(); }
    // Renders into L/R (cleared by callee). swell/pan come from the animator.
    void render (SectionContext& c, float* L, float* R, float swell, float panMod, float texMod);
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active; return n; }
    bool hasNote (int note) const { for (auto& v : voices) if (v.active && v.gate && v.currentNote() == note) return true; return false; }
private:
    VocalVoice* choose();
    VocalVoice voices[kVoices]; CinematicTextureEngine tex; PhaserDSP ph; ChorusDSP ch; CharacterProfile prof {}; bool profInit = false;
    uint64_t counter = 0; float lastPitch = -1, gl = 0, gr = 0, enable = 0, wS = 1; int idx = 0;
};
}
