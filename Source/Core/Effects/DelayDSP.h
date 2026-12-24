#pragma once
#include "../DSP/Common.h"
#include "../Params/ParamTable.h"
namespace choralis {
class DelayDSP { // stereo delay: clean / analog / ping-pong characters, cross feedback, filters in the loop, freeze
public:
    void prepare (double rate) { sr = (float) rate; for (auto& x : d) x.prepare ((int) (rate * 11)); reset(); }      // 11 s covers 2 bars at 45 bpm
    void reset() { for (auto& x : d) x.clear(); for (int c = 0; c < 2; ++c) { lp[c].z = hp[c].z = 0; } first = true; wet = 0; quiet = 1 << 30; }
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const float* g, double bpm) {
        const bool on = g[G::DlOn] > 0.5f, sync = g[G::DlSync] > 0.5f, fz = g[G::DlFreeze] > 0.5f; const int mode = (int) g[G::DlMode]; const float k = slewCoef (0.02f, (float) n, sr);
        const float wT = on ? g[G::DlMix] : 0; float pk = 0; for (int i = 0; i < n; ++i) pk = std::max (pk, std::fabs (inL[i]) + std::fabs (inR[i]));
        quiet = pk > 1e-6f ? 0 : std::min (quiet + n, 1 << 30); if ((wT < 1e-4f && wet < 1e-4f) || (quiet > (int) (sr * 60) && ! fz)) { wet = 0; for (int i = 0; i < n; ++i) { d[0].push (inL[i]); d[1].push (inR[i]); } std::memset (outL, 0, sizeof (float) * (size_t) n); std::memset (outR, 0, sizeof (float) * (size_t) n); return; }
        double ms[2] = { g[G::DlL], g[G::DlR] }; if (sync) for (int c = 0; c < 2; ++c) ms[c] = divisionBeats ((int) g[G::DlDivL + c]) * 60000.0 / bpm;
        ms[1] += g[G::DlOff]; lfo += 0.45 * n / sr; const float mod = g[G::DlMod] * (mode == 1 ? 1.6f : 1.0f) * 2.2f; float tg[2], stp[2];
        for (int c = 0; c < 2; ++c) {
            tg[c] = clampf ((float) (ms[c] * 0.001 * sr) + mod * 0.001f * sr * (1 + std::sin (kTwoPi * (float) std::fmod (lfo + c * 0.25, 1.0))), 8, (float) d[0].size() - 8);
            if (first) t0[c] = t1[c] = tg[c];
            if (x[c] >= 1 && std::fabs (tg[c] - t1[c]) > 0.02f * sr) { t0[c] = t1[c]; t1[c] = tg[c]; x[c] = 0; }              // big jumps crossfade (no pitch swoop) ...
            const float s = tg[c] - t1[c]; stp[c] = std::fabs (s) <= 0.02f * sr ? s / (float) n * std::min (1.0f, (float) n / (0.03f * sr)) : 0;          // ... small moves glide
        }
        first = false;
        fb += ((fz ? 1.0f : g[G::DlFb]) - fb) * k; frz += ((fz ? 1.0f : 0.0f) - frz) * k; const bool ping = g[G::DlPing] > 0.5f || mode == 2; pp += ((ping ? 1.0f : 0.0f) - pp) * k; cr += (g[G::DlCross] - cr) * k; wd += (g[G::DlWidth] * (mode == 2 ? 1.2f : 1.0f) - wd) * k;
        for (int c = 0; c < 2; ++c) { lp[c].set (g[G::DlLp] * (mode == 1 ? 0.55f : 1.0f), sr); hp[c].set (g[G::DlHp], sr); }
        const float w1 = wet + (wT - wet) * k, dw = (w1 - wet) / (float) n, xi = 1 / (0.05f * sr); const float drive = mode == 1 ? 1.7f : 1.0f; float w = wet;
        for (int i = 0; i < n; ++i) {
            float y[2]; for (int c = 0; c < 2; ++c) { t1[c] += stp[c]; y[c] = d[c].read (t1[c]); if (x[c] < 1) { y[c] = lerp (d[c].read (t0[c]), y[c], x[c]); x[c] = std::min (1.0f, x[c] + xi); } }
            float f[2]; for (int c = 0; c < 2; ++c) { const float a = hp[c].high (lp[c].low (y[c])); f[c] = lerp (a, y[c], frz); if (mode == 1) f[c] = lerp (softClip (f[c] * drive) / drive, f[c], frz); }
            const float in = 1 - frz, mono = (inL[i] + inR[i]) * 0.7f, iL = lerp (inL[i], mono, pp) * in, iR = inR[i] * (1 - pp) * in, xf = lerp (cr * 0.5f, 1.0f, pp) * in;     // ping-pong: full cross feedback, mono into left
            d[0].push (iL + softClip3 ((f[0] * (1 - xf) + f[1] * xf) * fb)); d[1].push (iR + softClip3 ((f[1] * (1 - xf) + f[0] * xf) * fb));
            const float m = 0.5f * (y[0] + y[1]), s = 0.5f * (y[0] - y[1]) * wd; outL[i] = (m + s) * w; outR[i] = (m - s) * w; w += dw;
        }
        wet = w1;
    }
private:
    static float softClip3 (float v) { return std::fabs (v) < 1 ? v : std::copysign (1 + softClip ((std::fabs (v) - 1) * 0.5f), v); }        // transparent below 0 dBFS, bounded above
    DelayLine d[2]; OnePole lp[2], hp[2]; float sr = 48000, t0[2] = {}, t1[2] = {}, x[2] = { 1, 1 }, fb = 0, frz = 0, pp = 0, cr = 0, wd = 1, wet = 0; double lfo = 0; bool first = true; int quiet = 1 << 30;
};
}
