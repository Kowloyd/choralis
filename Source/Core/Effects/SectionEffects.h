// Per-section Phaser and Chorus.
#pragma once
#include "../DSP/Common.h"
namespace choralis {
class PhaserDSP {
public:
    struct Params { bool on; int stages; float rate, depth, fb, mix, width; int shape; float offset; };
    void reset() { std::memset (z, 0, sizeof z); fb[0] = fb[1] = 0; wet = 0; }
    void process (float* L, float* R, int n, float sr, const Params& p) {
        const float wT = p.on ? p.mix : 0; if (wT < 1e-4f && wet < 1e-4f) { wet = 0; return; }
        ph += p.rate * n / sr; float* io[2] = { L, R }; const float c = slewCoef (0.02f, (float) n, sr), w1 = wet + (wT - wet) * c;
        static const int tap[4] = { 4, 6, 8, 12 }; for (int i = 0; i < 4; ++i) tw[i] += ((i == p.stages ? 1.0f : 0.0f) - tw[i]) * c;
        fbS += (p.fb - fbS) * c;
        for (int ch = 0; ch < 2; ++ch) {
            const float m = lfoShape (p.shape, ph + p.offset / 360 + ch * p.width * 0.5, 11), hz = 700 * std::exp2 (m * 2.2f * p.depth);
            const float g = tanApprox (kPi * std::min (hz, sr * 0.35f) / sr), aT = (g - 1) / (g + 1), da = (aT - coef[ch]) / (float) n; float a = coef[ch], w = wet; const float dw = (w1 - wet) / (float) n;
            for (int s = 0; s < n; ++s) {
                float x = io[ch][s] + softClip (fb[ch] * fbS), y = 0; 
                for (int k = 0; k < 12; ++k) { const float o = a * x + z[ch][k]; z[ch][k] = x - a * o; x = o; for (int i = 0; i < 4; ++i) if (tap[i] == k + 1) y += x * tw[i]; }
                fb[ch] = y; io[ch][s] = io[ch][s] * (1 - 0.5f * w) + y * 0.5f * w * 1.0f; a += da; w += dw;
            }
            coef[ch] = aT;
        }
        wet = w1;
    }
private:
    float z[2][12] = {}, fb[2] = {}, coef[2] = { -0.9f, -0.9f }, tw[4] = { 0, 1, 0, 0 }, wet = 0, fbS = 0; double ph = 0;
};

class ChorusDSP {
public:
    struct Params { bool on; int mode; float rate, depth, delay, fb, width, mix, offset; };
    void prepare (double rate) { const int n = (int) (rate * 0.12); d[0].prepare (n); d[1].prepare (n); reset(); }
    void reset() { d[0].clear(); d[1].clear(); wet = 0; first = true; }
    void process (float* L, float* R, int n, float sr, const Params& p) {
        if (p.mode != mode && wet < 0.004f) { mode = p.mode; first = true; }        // switch topology only while silent
        const float wT = p.on && p.mode == mode ? p.mix : 0; const float w1 = wet + (wT - wet) * slewCoef (p.mode == mode ? 0.03f : 0.006f, (float) n, sr);
        if (wT < 1e-4f && wet < 1e-3f && p.mode == mode) { wet = 0; for (int s = 0; s < n; ++s) { d[0].push (L[s]); d[1].push (R[s]); } return; }
        static const int taps[4] = { 1, 3, 2, 4 }; static const float dm[4] = { 1, 1, 0.6f, 2.0f }, rm[4] = { 1, 1.35f, 0.6f, 0.45f }, dep[4] = { 1, 0.8f, 0.7f, 1.8f };
        const int T = taps[mode]; ph += p.rate * rm[mode] * n / sr; float da[2][4], dd[2][4];
        for (int c = 0; c < 2; ++c) for (int t = 0; t < T; ++t) {
            const double q = ph * (1 + 0.13 * t) + (double) t / T + (mode == 2 ? c * 0.5 : c * p.offset / 360.0);
            const float m = std::sin (kTwoPi * (float) (q - std::floor (q)));
            const float ms = p.delay * dm[mode] * (1 + 0.27f * (float) t) + p.depth * dep[mode] * std::min (6.0f, p.delay * 0.45f) * m, v = clampf (ms * 0.001f * sr, 4, (float) d[0].size() - 4);
            if (first) last[c][t] = v; da[c][t] = last[c][t]; dd[c][t] = (v - last[c][t]) / (float) n; last[c][t] = v;
        }
        first = false; const float g = 1 / std::sqrt ((float) T), dw = (w1 - wet) / (float) n; float w = wet;
        for (int s = 0; s < n; ++s) {
            float y[2] = {}; for (int c = 0; c < 2; ++c) for (int t = 0; t < T; ++t) { y[c] += d[c].read (da[c][t]) * ((t & 1) && mode != 0 ? -g : g); da[c][t] += dd[c][t]; }
            if (mode == 2) { const float a = y[0] - 0.4f * y[1], b = y[1] - 0.4f * y[0]; y[0] = a; y[1] = b; }
            const float m = 0.5f * (y[0] + y[1]), sd = 0.5f * (y[0] - y[1]) * (0.3f + p.width * (mode == 3 ? 1.5f : 1.0f)); y[0] = m + sd; y[1] = m - sd;
            d[0].push (L[s] + softClip (y[0] * p.fb)); d[1].push (R[s] + softClip (y[1] * p.fb));
            L[s] = L[s] * (1 - 0.4f * w) + y[0] * w; R[s] = R[s] * (1 - 0.4f * w) + y[1] * w; w += dw;
        }
        wet = w1;
    }
private:
    DelayLine d[2]; float last[2][4] = {}, wet = 0; double ph = 0; int mode = 1; bool first = true;
};
} // namespace choralis
