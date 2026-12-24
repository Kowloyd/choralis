// LUSH BIG: 16-line feedback delay network with modulated lines, input diffusion,
// frequency-dependent decay, octave shimmer in the loop and infinite freeze.
#pragma once
#include "../DSP/Common.h"
#include "../Params/ParamTable.h"
namespace choralis {
class LushBigReverbDSP {
public:
    static constexpr int N = 16;
    void prepare (double rate) {
        sr = (float) rate; for (auto& l : line) l.prepare ((int) (rate * 0.36)); for (auto& p : pre) p.prepare ((int) (rate * 0.40)); for (auto& c : ap) for (auto& a : c) a.prepare ((int) (rate * 0.03)); shift.prepare ((int) (rate * 0.2)); reset();
    }
    void reset() { for (auto& l : line) l.clear(); for (auto& p : pre) p.clear(); for (auto& c : ap) for (auto& a : c) a.clear(); shift.clear(); std::memset (lpz, 0, sizeof lpz); for (int c = 0; c < 2; ++c) { lo[c].z = hi[c].z = 0; dc[c].z = 0; } shLp.z = 0; shHp.z = 0; first = true; wet = 0; quiet = 1 << 30; shOut = 0; }
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const float* g) {
        const bool fz = g[G::RvFreeze] > 0.5f; const int mode = (int) g[G::RvMode]; const float wT = g[G::RvOn] > 0.5f ? g[G::RvMix] : 0, k = slewCoef (0.03f, (float) n, sr);
        float pk = 0; for (int i = 0; i < n; ++i) pk = std::max (pk, std::fabs (inL[i]) + std::fabs (inR[i])); quiet = pk > 1e-6f ? 0 : std::min (quiet + n, 1 << 30);
        if ((wT < 1e-4f && wet < 1e-4f) || (quiet > (int) (sr * 150) && ! fz)) { wet = 0; std::memset (outL, 0, sizeof (float) * (size_t) n); std::memset (outR, 0, sizeof (float) * (size_t) n); return; }
        static const float base[N] = { 31.7f, 35.3f, 38.9f, 41.9f, 45.1f, 49.3f, 53.3f, 57.7f, 61.3f, 66.1f, 71.9f, 76.3f, 82.1f, 88.7f, 95.9f, 103.3f };   // ms, mutually detuned
        static const float ms[] = { 1.0f, 1.55f, 1.35f }, md[] = { 1.0f, 1.45f, 5.0f }, mm[] = { 1.0f, 1.2f, 1.5f };
        const float c1 = first ? 1.0f : slewCoef (0.35f, (float) n, sr); size += (g[G::RvSize] * ms[mode] - size) * c1; preT += (g[G::RvPre] * 0.001f * sr + 2 - preT) * (first ? 1.0f : slewCoef (0.1f, (float) n, sr));
        const float dec = std::min (90.0f, g[G::RvDecay] * md[mode]); const float mod = g[G::RvMod] * mm[mode] * 0.00055f * sr; float dst[N], step[N], gn[N];
        for (int i = 0; i < N; ++i) {
            lfo[i] += (0.11f + 0.043f * (float) i) * (float) n / sr; lfo[i] -= std::floor (lfo[i]);
            dst[i] = clampf (base[i] * size * 0.001f * sr + mod * (1 + std::sin (kTwoPi * lfo[i])), 8, (float) line[0].size() - 8); if (first) len[i] = dst[i]; step[i] = (dst[i] - len[i]) / (float) n;
            gn[i] = fz ? 1.0f : std::exp (-6.9078f * dst[i] / (dec * sr));
        }
        const float dmp = fz ? 1.0f : 1 - std::exp (-kTwoPi * std::min (15000 * std::exp2 (-4.2f * g[G::RvDamp]), sr * 0.45f) / sr);
        const float dif = 0.72f * g[G::RvDiff]; const float shim = (fz ? 0.0f : g[G::RvShim]) * 0.85f; const float inT = fz ? 0.0f : 1.0f;
        for (int c = 0; c < 2; ++c) { hi[c].set (g[G::RvHigh], sr); lo[c].set (g[G::RvLow], sr); dc[c].set (18, sr); } shLp.set (5200, sr); shHp.set (300, sr);
        const float w1 = wet + (wT - wet) * k, dw = (w1 - wet) / (float) n, win = 0.085f * sr; float w = wet; static const float apMs[4] = { 4.77f, 7.31f, 12.73f, 19.31f };
        static const float erMs[2][9] = { { 7.3f, 12.9f, 19.7f, 26.1f, 33.8f, 43.7f, 55.3f, 68.9f, 83.1f }, { 8.9f, 14.3f, 18.1f, 28.7f, 36.7f, 41.9f, 58.1f, 65.3f, 87.7f } }, erG[9] = { 0.52f, -0.41f, 0.44f, 0.33f, -0.30f, 0.27f, -0.21f, 0.18f, 0.13f };
        int erTap[2][9]; const float ers = std::min (1.25f, 0.5f + 0.5f * g[G::RvSize]) * 0.001f * sr; for (int c = 0; c < 2; ++c) for (int k = 0; k < 9; ++k) erTap[c][k] = (int) (erMs[c][k] * ers);
        for (int s = 0; s < n; ++s) {
            inG += (inT - inG) * 0.0007f; shS += (shim - shS) * 0.0007f; float x[2] = { inL[s] * inG, inR[s] * inG };
            for (int c = 0; c < 2; ++c) {
                pre[c].push (x[c]); float v = pre[c].read (preT);
                for (int a = 0; a < 4; ++a) { const float z = ap[c][a].tap ((int) (apMs[a] * (c ? 1.07f : 1.0f) * 0.001f * sr)), u = v + z * -dif; v = z + u * dif; ap[c][a].push (u); }
                x[c] = v;
            }
            // early reflections: irregular taps give the choir a room before the tail builds up
            float er[2] = {}; for (int c = 0; c < 2; ++c) for (int k = 0; k < 9; ++k) er[c] += pre[(k & 1) ? 1 - c : c].tap ((int) preT + erTap[c][k]) * erG[k];
            float y[N], sl = 0, sr2 = 0; for (int i = 0; i < N; ++i) { len[i] += step[i]; const float r = line[i].read (len[i]); lpz[i] += dmp * (r - lpz[i]); y[i] = lpz[i] * gn[i]; }
            for (int i = 0; i < N; i += 2) { sl += (i & 2) ? -y[i] : y[i]; sr2 += (i & 2) ? -y[i + 1] : y[i + 1]; }
            // octave-up shimmer: two crossfaded read heads
            shift.push (shHp.high ((sl + sr2) * 0.5f)); shPh += 1 / win; if (shPh >= 1) shPh -= 1; const float p2 = shPh >= 0.5f ? shPh - 0.5f : shPh + 0.5f;
            const float a1 = std::min (shPh, 1 - shPh) * 2, h = shift.read (4 + (1 - shPh) * win) * smoothstep (a1) + shift.read (4 + (1 - p2) * win) * smoothstep (1 - a1); shOut = softClip (shLp.low (h) * shS);
            for (int j = 1; j < N; j <<= 1) for (int i = 0; i < N; i += j << 1) for (int q = i; q < i + j; ++q) { const float a = y[q], b = y[q + j]; y[q] = a + b; y[q + j] = a - b; }     // Hadamard mix
            for (int i = 0; i < N; ++i) { const float v = y[i] * 0.25f + (x[i & 1] + shOut) * 0.34f; line[i].push (std::fabs (v) < 2 ? v : std::copysign (2 + softClip (std::fabs (v) - 2), v)); }
            float L = lo[0].high (hi[0].low (sl + er[0] * 0.55f)), R = lo[1].high (hi[1].low (sr2 + er[1] * 0.55f)); const float m = 0.5f * (L + R), d = 0.5f * (L - R) * wdt; outL[s] = (m + d) * w * 0.62f; outR[s] = (m - d) * w * 0.62f; w += dw;
        }
        wdt += (g[G::RvWidth] * 1.15f - wdt) * k; wet = w1; first = false;
    }
private:
    DelayLine line[N], pre[2], ap[2][4], shift; OnePole lo[2], hi[2], dc[2], shLp, shHp; float lpz[N] = {}, len[N] = {}, lfo[N] = { 0, .13f, .29f, .41f, .57f, .68f, .83f, .94f, .07f, .21f, .35f, .49f, .62f, .76f, .88f, .99f };
    float sr = 48000, size = 1, preT = 2, wet = 0, inG = 1, shS = 0, shPh = 0, shOut = 0, wdt = 1; bool first = true; int quiet = 1 << 30;
};
class OutputStage { // DC blocker, look-ahead-free peak limiter with soft knee, NaN guard
public:
    void prepare (double rate) { sr = (float) rate; env = 0; g = 0; for (auto& d : dc) { d.set (6, sr); d.z = 0; } }
    // returns false if a non-finite sample was found (caller resets DSP)
    bool process (float* L, float* R, int n, float gain, bool limit) {
        const float rel = std::exp (-1 / (0.18f * sr)), att = 1 - std::exp (-1 / (0.0006f * sr)), dg = (gain - g) / (float) n; bool ok = true;
        for (int i = 0; i < n; ++i) {
            g += dg; float l = dc[0].high (L[i]) * g, r = dc[1].high (R[i]) * g; if (! std::isfinite (l + r)) { l = r = 0; ok = false; }
            const float p = std::max (std::fabs (l), std::fabs (r)); env = p > env ? env + (p - env) * att : p + (env - p) * rel;
            if (limit) { const float a = env > 0.8f ? 0.8f / env : 1; l = knee (l * a); r = knee (r * a); }
            L[i] = l; R[i] = r;
        }
        if (! ok) { env = 0; dc[0].z = dc[1].z = 0; }
        return ok;
    }
private:
    static float knee (float x) { const float a = std::fabs (x); return a <= 0.8f ? x : std::copysign (0.8f + 0.17f * softClip ((a - 0.8f) / 0.17f), x); }     // hard ceiling 0.97
    OnePole dc[2]; float sr = 48000, env = 0, g = 0;
};
}
