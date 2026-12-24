#pragma once
#include "Common.h"
namespace choralis {
// Control-rate ADSR; the voice interpolates linearly between chunk values.
class ADSREnvelope {
public:
    void trigger (bool soft = false) { stage = Attack; toSustain = soft; }                       // continues from current value: no click
    void release()  { if (stage != Idle) stage = Release; }
    void kill()     { stage = Idle; v = 0; }
    bool active() const { return stage != Idle; }
    bool releasing() const { return stage == Release; }
    float value() const { return v; }
    float advance (float n, float sr, float a, float d, float s, float r) {
        const float dt = n / sr;
        switch (stage) {
            case Attack:  v += dt / std::max (a, 0.001f); if (toSustain && s > 0.3f && v >= s) { v = s; stage = Decay; } else if (v >= 1) { v = 1; stage = Decay; } break;
            case Decay:   v += (s - v) * (1 - fexp2 (-dt * 7.2135f / std::max (d, 0.005f))); break;
            case Release: v -= v * (1 - fexp2 (-dt * 8.6562f / std::max (r, 0.005f))); if (v < 1.0e-4f) kill(); break;
            case Idle:    v = 0; break;
        }
        return v;
    }
private:
    enum Stage { Idle, Attack, Decay, Release } stage = Idle;
    float v = 0; bool toSustain = false;      // soft: rise only to the sustain level (legato, no new accent)
};
}
