// CHORALIS engine facade: plain C++20, no framework. Hosts only need this header.
#pragma once
#include <atomic>
#include <memory>
#include "Effects/DelayDSP.h"
#include "Effects/LushBigReverbDSP.h"
#include "Harmony/HarmonyEngine.h"
#include "Modulation/Modulators.h"
#include "Performance/Performer.h"
namespace choralis {
struct MidiEvent { int offset = 0; uint8_t status = 0, d1 = 0, d2 = 0; };
struct Transport { double bpm = 120, ppq = 0; bool playing = false, valid = false; };

class ChoralisEngine {
public:
    ChoralisEngine(); ~ChoralisEngine();
    void prepare (double sampleRate);          // allocates; never call from the audio thread
    void reset();                              // real-time safe silence
    // base: kParams plain values; slots: modulation map. Events must be sorted by offset. Real-time safe.
    void process (float* L, float* R, int n, const float* base, const ModSlots& slots, const MidiEvent* ev, int nEv, const Transport&);
    void requestDuck() { duckReq.store (true, std::memory_order_relaxed); }       // short fade around a preset change

    struct Status { std::atomic<int> voices { 0 }, singers { 0 }, step[4] { -1, -1, -1, -1 }, note[4] { -1, -1, -1, -1 }, chordRoot { -1 }, chordType { -1 }, chordBass { 0 }, resets { 0 }; std::atomic<float> level[4] {}, outL { 0 }, outR { 0 }; };
    const Status& status() const { return stat; }
    static constexpr int kSingerBudget = 192;  // explicit CPU ceiling for ensemble rendering
private:
    struct Impl; std::unique_ptr<Impl> d; float sendR[4] = {}, sendD[4] = {}; Status stat; std::atomic<bool> duckReq { false };
};
}
