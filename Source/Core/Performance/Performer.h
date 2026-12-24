// Per-section performance layer: held-note bookkeeping, Arpeggiator and Sequencer16.
#pragma once
#include "../Voice/VocalSection.h"
namespace choralis {
struct ClockView { double ppq = 0, perSample = 0; bool locked = false; };    // locked: follows a running host timeline

class StepClock {            // Pure function of musical position: cannot drift.
public:
    void reset() { last = kNone; }
    bool due (double ppq, double div, float swing, int64_t& index) { index = indexAt (ppq, div, swing); if (index == last) return false; last = index; return true; }
    void arm (double ppq, double div, float swing) { last = indexAt (ppq, div, swing); }
    static double toNext (double ppq, double div, float swing) { const double pair = 2 * div, r = ppq - std::floor (ppq / pair) * pair, m = div * (1 + swing * 0.66); return (r < m - kEps ? m : pair) - r; }
private:
    static constexpr int64_t kNone = INT64_MIN; static constexpr double kEps = 1e-7; int64_t last = kNone;
    static int64_t indexAt (double ppq, double div, float swing) { const double pair = 2 * div, q = std::floor (ppq / pair + 1e-9), r = ppq - q * pair; return (int64_t) q * 2 + (r >= div * (1 + swing * 0.66) - kEps ? 1 : 0); }
};

class SectionPerformer {
public:
    struct Held { int note = 0, ch = 1, src = 0; float vel = 0.8f; bool struck = false; };
    static constexpr int kMax = 64;
    void prepare (int index) { rng.seed ((uint32_t) (index + 91)); seed = (uint32_t) index * 7919u + 5; reset(); }
    void reset() { nBase = nChord = nSnd = 0; mode = 0; arpC.reset(); seqC.reset(); arpN = seqBase = 0; seqOff = 0; arpPrevSync = -1; stepNow = -1; vowel = 0; }
    // New allocation result. onEvent: caused by a note-on.
    void setNotes (const Held* base, int nb, const Held* chord, int nc, bool onEvent, VocalSection&, const SectionContext&);
    // Fires everything due at the current position; returns samples until the next event.
    int tick (VocalSection&, const SectionContext&, const ClockView& host, const ClockView& internal);
    void advance (int n) { for (int i = 0; i < nSnd; ++i) if (snd[i].off < (1 << 29)) snd[i].off -= n; }
    int currentStep() const { return stepNow; }
    float vowel = 0, breath = 0, dyn = 1, bright = 0;          // current step's modulation lanes
private:
    struct Sounding { int note, off; };
    Held base[kMax], chord[kMax]; int nBase = 0, nChord = 0; Sounding snd[kMax]; int nSnd = 0, mode = 0, stepNow = -1;
    StepClock arpC, seqC; int64_t arpN = 0, seqBase = 0; double seqOff = 0; int arpPrevSync = -1; uint32_t seed = 1; Rng rng; double arpFree = 0; bool arpStart = false; int transposeNow = 0;
    void play (VocalSection&, const SectionContext&, NoteSpec, int len); void stopAll (VocalSection&); void stopAllBut (VocalSection&, const int* keep, int n);
    void direct (VocalSection&, const SectionContext&, bool onEvent); void arpStep (VocalSection&, const SectionContext&, int64_t idx, int len, int transpose, float velMul, bool mute);
    int64_t orderedStep (int64_t c, int len, const float* p) const;
};
}
