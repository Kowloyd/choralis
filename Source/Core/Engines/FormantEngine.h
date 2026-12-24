// Excitation (band-limited glottal source) and a 4-lane x 6-region parallel resonator bank.
#pragma once
#include "../DSP/Simd.h"
#include "Vowels.h"
namespace choralis {

class GlottalSource { // mip-mapped single-cycle table, computed once from a harmonic series
public:
    static constexpr int kBits = 11, kSize = 1 << kBits, kMips = 20;
    static const GlottalSource& get() { static const GlottalSource g; return g; }
    const float* tableFor (float hz, float sr) const {
        const float h = 0.45f * sr / std::max (hz, 8.0f);
        int m = (int) (2 * flog2 (700.0f / std::max (h, 1.0f)) + 0.999f);
        return t[(size_t) std::clamp (m, 0, kMips - 1)].data();
    }
private:
    std::vector<std::vector<float>> t;
    GlottalSource() {
        std::vector<double> acc ((size_t) kSize, 0.0); t.resize ((size_t) kMips); int done = 0; double pw = 0;
        for (int m = kMips - 1; m >= 0; --m) {                                  // accumulate from few to many harmonics
            const int H = std::max (1, (int) (700.0 / std::pow (2.0, m * 0.5)));
            for (int k = done + 1; k <= H; ++k) {
                const double a = std::pow (k, -0.45), ph = 1.9 * std::sqrt ((double) k), w = 2 * 3.141592653589793 * k / kSize;
                double re = std::cos (ph), im = std::sin (ph); const double cr = std::cos (w), ci = std::sin (w);
                for (auto& s : acc) { s += a * im; const double nr = re * cr - im * ci; im = re * ci + im * cr; re = nr; }
                pw += a * a * 0.5;
            }
            done = std::max (done, H);
            const double g = 1.0 / std::sqrt (pw); auto& o = t[(size_t) m]; o.resize ((size_t) kSize + 1);
            for (int i = 0; i < kSize; ++i) o[(size_t) i] = (float) (acc[(size_t) i] * g);
            o[(size_t) kSize] = o[0];
        }
    }
};

class FormantBank {
public:
    static constexpr int kLanes = 4, kN = kFormants * kLanes;
    void reset() { std::memset (ic1, 0, sizeof ic1); std::memset (ic2, 0, sizeof ic2); }
    void setRegion (int region, int lane, float hz, float bw, float gain, float sr) {
        hz = clampf (hz, 60, sr * 0.38f); const int i = region * kLanes + lane;
        const float g = tanApprox (kPi * hz / sr), k = clampf (bw / hz, 0.01f, 1.8f);
        a1[i] = 1 / (1 + g * (g + k)); a2[i] = g * a1[i]; a3[i] = g * a2[i];
        amp[i] = k * gain * ((region & 1) ? -1.0f : 1.0f);                       // alternating polarity avoids inter-formant nulls
    }
    // in/out: interleaved lanes [frame * 4 + lane]
    void process (const float* in, float* out, int n) {
        F4 s1[kFormants], s2[kFormants], A1[kFormants], A2[kFormants], A3[kFormants], G[kFormants];
        for (int f = 0; f < kFormants; ++f) { const int o = f * 4; s1[f] = F4::load (ic1 + o); s2[f] = F4::load (ic2 + o); A1[f] = F4::load (a1 + o); A2[f] = F4::load (a2 + o); A3[f] = F4::load (a3 + o); G[f] = F4::load (amp + o); }
        for (int s = 0; s < n; ++s) {
            const F4 x = F4::load (in + s * 4); F4 y;
            for (int f = 0; f < kFormants; ++f) {
                const F4 v3 = x - s2[f], v1 = A1[f] * s1[f] + A2[f] * v3, v2 = s2[f] + A2[f] * s1[f] + A3[f] * v3;
                s1[f] = v1 + v1 - s1[f]; s2[f] = v2 + v2 - s2[f]; y = y + v1 * G[f];
            }
            y.store (out + s * 4);
        }
        for (int f = 0; f < kFormants; ++f) { s1[f].store (ic1 + f * 4); s2[f].store (ic2 + f * 4); }
    }
private:
    alignas (16) float ic1[kN] = {}, ic2[kN] = {}, a1[kN] = {}, a2[kN] = {}, a3[kN] = {}, amp[kN] = {};
};
} // namespace choralis
