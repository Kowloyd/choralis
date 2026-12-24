// Granular cloud engine. Source material is the section's own live synthesis, continuously
// recorded into a ring buffer - no samples involved.
#pragma once
#include "../DSP/Common.h"
namespace choralis {
class CinematicTextureEngine {
public:
    static constexpr int kGrains = 40;
    struct Params { float mix, sizeMs, density, pos, pitch, rand, layer, move, fb, spread; };
    void prepare (double rate) { sr = (float) rate; const int n = (int) (rate * 3.0); bl.prepare (n); br.prepare (n); reset(); }
    void reset() { bl.clear(); br.clear(); for (auto& g : grains) g.on = false; next = 0; lfo = 0; fbL = fbR = 0; mixS = 0; silent = 1 << 30; }
    bool idle() const { return silent > (int) (sr * 4); }
    // feedL/R: raw section signal; adds the cloud to outL/outR
    void process (const float* fl, const float* fr, float* L, float* R, int n, const Params& p) {
        float peak = 0; for (int i = 0; i < n; ++i) peak = std::max (peak, std::fabs (fl[i]) + std::fabs (fr[i]));
        silent = peak > 1.0e-5f ? 0 : std::min (silent + n, 1 << 30);
        if (idle() || (p.mix < 1.0e-4f && mixS < 1.0e-4f)) { for (int i = 0; i < n; ++i) { bl.push (fl[i]); br.push (fr[i]); } return; }
        lfo += (double) n / sr * 0.07; const float mv = p.move * lfoShape (4, lfo, 77);
        const float gain = 1.5f / std::sqrt (std::max (1.0f, p.density * p.sizeMs * 0.001f));
        const float dm = (p.mix - mixS) * std::min (1.0f, (float) n / (0.02f * sr)) / (float) n;
        const float range = (float) bl.size() - 8;
        for (int i = 0; i < n; ++i) {
            if ((next -= 1) <= 0) { spawn (p, mv, range); next = sr / p.density * (1 + p.rand * 0.8f * rng.bi()); }
            float l = 0, r = 0;
            for (int a = 0; a < nAct; ) {
                Grain& g = grains[act[a]];
                const float w = g.t < 0.5f ? g.t * 2 : 2 - g.t * 2, e = w * w * (3 - 2 * w);
                const float s = (g.ch ? br : bl).read (g.d) * e; l += s * g.gl; r += s * g.gr;
                g.d += 1 - g.rate; g.t += g.dt;                                   // +1 because the write head advances
                if (g.t >= 1 || g.d < 2 || g.d > range) { g.on = false; act[a] = act[--nAct]; } else ++a;
            }
            l *= gain; r *= gain; mixS += dm;
            bl.push (fl[i] + softClip (fbL * p.fb)); br.push (fr[i] + softClip (fbR * p.fb));
            fbL = r; fbR = l;                                                      // crossed feedback widens the cloud
            L[i] += l * mixS * 1.6f; R[i] += r * mixS * 1.6f;
        }
    }
private:
    struct Grain { bool on = false, ch = false; float d = 0, rate = 1, t = 0, dt = 0, gl = 0, gr = 0; } grains[kGrains];
    int act[kGrains] = {}, nAct = 0;
    DelayLine bl, br; Rng rng; float sr = 48000, next = 0, fbL = 0, fbR = 0, mixS = 0; double lfo = 0; int silent = 1 << 30;
    void spawn (const Params& p, float mv, float range) {
        if (nAct >= kGrains) return;
        int i = 0; while (i < kGrains && grains[i].on) ++i;
        if (i == kGrains) return;
        Grain& g = grains[i]; const float len = p.sizeMs * 0.001f * sr * (1 + p.rand * 0.4f * rng.bi());
        float st = p.pitch + p.rand * 0.12f * rng.bi();
        if (rng.uni() < p.layer * 0.7f) { static const float lay[] = { 12, 12, -12, 7, 19 }; st += lay[rng.next() % 5]; }
        g.rate = std::exp2 (st / 12); const float need = std::max (0.0f, (g.rate - 1) * len) + 16;
        const float pos = clampf (p.pos + mv * 0.4f + p.rand * 0.3f * rng.bi(), 0, 1);
        g.d = clampf (need + pos * sr * 1.6f, need, range - len * std::max (0.0f, 1 - g.rate) - 8);
        if (g.d < need) return;
        g.t = 0; g.dt = 1 / len; g.ch = rng.next() & 1; const float pan = p.spread * rng.bi();
        g.gl = std::sqrt (0.5f * (1 - pan)); g.gr = std::sqrt (0.5f * (1 + pan)); g.on = true; act[nAct++] = i;
    }
};
} // namespace choralis
