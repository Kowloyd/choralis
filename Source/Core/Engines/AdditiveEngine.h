// 16-partial additive engine using complex rotators, re-seeded from exact phase every chunk.
#pragma once
#include "../DSP/Simd.h"
namespace choralis {
class AdditiveEngine {
public:
    static constexpr int kH = 16;
    void reset (Rng& r) { for (int k = 0; k < kH; ++k) { ph[k] = r.uni(); det[k] = r.bi(); mph[k] = r.uni(); amp[k] = 0; } }
    // target[k]: linear partial level. Adds to outL/outR.
    void process (float hz, float sr, float detuneCt, const float* target, float* L, float* R, int n) {
        alignas (32) float re[kH], im[kH], cr[kH], ci[kH], a[kH], da[kH], pl[kH], pr[kH];
        const float inv = 1.0f / (float) n;
        for (int k = 0; k < kH; ++k) {
            const float f = hz * (float) (k + 1) * (1 + det[k] * detuneCt * 0.000577790f), w = f / sr;
            const float fade = clampf ((0.46f - w) * 20, 0, 1);                  // partials fade before Nyquist
            re[k] = fsin1 (ph[k] + 0.25f); im[k] = fsin1 (ph[k]);
            const float wc = std::min (w, 0.49f); cr[k] = fsin1 (wc + 0.25f); ci[k] = fsin1 (wc);
            const float t = target[k] * fade; a[k] = amp[k]; da[k] = (t - amp[k]) * inv; amp[k] = t;
            ph[k] += wc * (float) n; ph[k] -= ffloor (ph[k]);
            const float p = k == 0 ? 0 : ((k & 1) ? 0.45f : -0.45f); pl[k] = 1 - std::max (0.0f, p); pr[k] = 1 + std::min (0.0f, p);
        }
        F4 r[4], i[4], A[4], c[4], d[4], D[4], Pl[4], Pr[4]; int G = 0;                 // only partial groups that are audible
        for (int g = 0; g < kH; g += 4) {
            if (a[g] + a[g + 1] + a[g + 2] + a[g + 3] + amp[g] + amp[g + 1] + amp[g + 2] + amp[g + 3] < 1.0e-5f) continue;
            r[G] = F4::load (re + g); i[G] = F4::load (im + g); A[G] = F4::load (a + g); c[G] = F4::load (cr + g); d[G] = F4::load (ci + g); D[G] = F4::load (da + g); Pl[G] = F4::load (pl + g); Pr[G] = F4::load (pr + g); ++G;
        }
        for (int s = 0; s < n && G; ++s) {
            F4 l, q;
            for (int g = 0; g < G; ++g) { const F4 y = i[g] * A[g]; l = l + y * Pl[g]; q = q + y * Pr[g]; A[g] = A[g] + D[g]; const F4 t = r[g] * c[g] - i[g] * d[g]; i[g] = r[g] * d[g] + i[g] * c[g]; r[g] = t; }
            L[s] += l.sum(); R[s] += q.sum();
        }
    }
    float mph[kH] = {};
private:
    float ph[kH] = {}, det[kH] = {}, amp[kH] = {};
};
} // namespace choralis
