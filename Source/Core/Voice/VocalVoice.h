// One polyphonic voice = up to 16 virtual singers sharing four vocal-tract lanes.
#pragma once
#include "../DSP/Envelope.h"
#include "../Engines/AdditiveEngine.h"
#include "../Engines/FormantEngine.h"
#include "SectionContext.h"
namespace choralis {
class VocalVoice {
public:
    void init (uint32_t seed) { rng.seed (seed); }
    void start (const NoteSpec& s, float fromPitch, float glideSec, const SectionContext& c);
    // Soft legato without pitch slide: the same singers start the new note under the fading old one.
    void startFrom (const VocalVoice& old, const NoteSpec& s, const SectionContext& c);
    void fadeOut (float seconds) { softOut = seconds; release(); }
    void legatoTo (const NoteSpec& s, float glideSec, const SectionContext& c);
    void retrigger (float vel) { spec.vel = vel; gate = true; softIn = softOut = 0; sinceOff = 0; env1.trigger(); env2.trigger(); vowT = 0; burst = 1; }
    void release() { if (gate) { gate = false; sinceOff = 0; env1.release(); env2.release(); } }
    void stealFor (const NoteSpec& s, float from, float glide) { pending = true; pendSpec = s; pendFrom = from; pendGlide = glide; gate = true; }
    void kill() { active = gate = pending = false; env1.kill(); env2.kill(); }
    // Adds to L/R and to the texture feed; returns env2 contribution for section-level targets.
    void render (const SectionContext& c, float* L, float* R, float* fl, float* fr);

    bool active = false, gate = false, pending = false;
    NoteSpec spec; uint64_t age = 0; float held = 0, sinceOff = 0, level = 0, env2Out = 0;
    int currentNote() const { return pending ? pendSpec.note : spec.note; }
    float pitchNow() const { return pitch; }
    int singersActive() const { return nSing; }
private:
    struct Singer { uint32_t ph = 0; float det = 0, drift = 0, vph = 0, vr = 0, vd = 0, delay = 0, lag = 0, dyn = 0, g = 0, jit = 0, vw = 0, sw = 0, scoop = 0, vt = 0; bool on = false; };
    Singer sing[16]; FormantBank bank[2]; bool bank2 = false; int tail2 = 0; AdditiveEngine add; ADSREnvelope env1, env2; Rng rng;
    alignas (16) float tilt[8] = {}, nLp[4] = {}, nFl[4] = {}, airLp[4] = {}, airLp2[4] = {}, chest[8] = {}, outF1[4] = {}, outF2[4] = {}; uint32_t nz[4] = { 1, 2, 3, 4 }; float wh1[4] = {}, wh2[4] = {};
    FormantSet cur {}; float laneForm[kFormants][8] = {}, laneGain[kFormants][8] = {}, laneWalk[2][8] = {}, laneTilt[8] = {}, flux[2][16] = {};
    float laneSp = 0, nasal = 0, artPos = 0, vowT = 0, vowRnd = 0, vowRndT = 0, burst = 0, brRnd = 0;
    float pitch = 60, glFrom = 60, glTo = 60, glT = 1, glDur = 0.1f, glCurve = 0, formSlew = 0.012f, formHold = 0, vibT = 0;
    float bendS = 0, prS = 0, tmS = 0, gainNow = 0, noiseG = 0, airG = 0, fmG = 0, stealG = 1, brDrift = 0, cutS = 14; float airEnv = 0, airRise = 0.06f, softIn = 0, softOut = 0, soft = 0; int nSing = 0; bool fresh = true;
    NoteSpec pendSpec; float pendFrom = 60, pendGlide = 0;
};
} // namespace choralis
