#include "SATBVoiceAllocator.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace choralis {
float SATBVoiceAllocator::suitability (int n, const SectionRange& r) {
    const float c = 0.5f * (float) (r.lo + r.hi), half = std::max (1.0f, 0.5f * (float) (r.hi - r.lo)), d = std::fabs ((float) n - c) / half;
    float cost = d * d * 2.2f;                                                      // comfortable tessitura
    if (n < r.lo) cost += 3 + 1.6f * (float) (r.lo - n);
    if (n > r.hi) cost += 3 + 1.6f * (float) (n - r.hi);
    return cost;
}
void SATBVoiceAllocator::assign (const AllocNote* nt, int N, const AllocConfig& c, int* out) {
    N = std::min (N, kMax); int en = 0; for (auto& r : c.range) en += r.enabled;
    if (en == 0) { for (int i = 0; i < N; ++i) out[i] = -1; return; }
    // State: section s of note i, and how many notes s already holds. Notes run high->low, so with
    // crossing protection the section index may only stay or increase.
    constexpr float INF = 1e9f; static constexpr int C = 17;
    struct Cell { float v; int8_t ps, pc; }; Cell dp[kMax][4][C];
    auto load = [&] (int k) { return k <= 1 ? 0.0f : 7.0f + 2.5f * (float) (k - 1); };   // spreading notes beats stacking them
    auto cost = [&] (int i, int s) {
        const int n = nt[i].note; float v = suitability (n, c.range[(size_t) s]);
        if (c.previous[(size_t) s] >= 0) v += c.leading * std::min (12.0f, std::fabs ((float) (n - c.previous[(size_t) s]))) * 0.55f;      // minimal movement
        if (nt[i].current >= 0 && nt[i].current != s) v += nt[i].locked ? 40.0f : 1.0f;                                         // voice continuity
        // Conceptual order: with a full chord the i-th note belongs to the i-th voice.
        if (N >= 2) { const float want = (float) i * 3.0f / (float) (N - 1); v += 0.6f * std::fabs (want - (float) s) * (N >= 4 ? 2.0f : 1.0f); }
        return v; };
    for (int i = 0; i < N; ++i) for (int s = 0; s < 4; ++s) for (int k = 0; k < C; ++k) {
        Cell& x = dp[i][s][k]; x = { INF, -1, -1 };
        if (! c.range[(size_t) s].enabled || k == 0) continue;
        const float base = cost (i, s) + load (k);
        if (i == 0) { if (k == 1) x.v = base; continue; }
        if (k > 1) { const auto& q = dp[i - 1][s][k - 1]; if (q.v + base < x.v) x = { q.v + base, (int8_t) s, (int8_t) (k - 1) }; }
        else for (int t = 0; t < 4; ++t) {
            if (t == s || (c.crossing && t > s)) continue;
            for (int q = 1; q < C; ++q) if (dp[i - 1][t][q].v + base < x.v) x = { dp[i - 1][t][q].v + base, (int8_t) t, (int8_t) q };
        }
    }
    int bs = 0, bk = 1; float bv = INF * 2; for (int s = 0; s < 4; ++s) for (int k = 1; k < C; ++k) if (N > 0 && dp[N - 1][s][k].v < bv) { bv = dp[N - 1][s][k].v; bs = s; bk = k; }
    if (bv >= INF) { for (int i = 0; i < N; ++i) { out[i] = 0; for (int s = 0; s < 4; ++s) if (c.range[(size_t) s].enabled) { out[i] = s; } } return; }
    for (int i = N - 1; i >= 0; --i) { out[i] = bs; const auto& x = dp[i][bs][bk]; bs = x.ps; bk = x.pc; if (bs < 0) break; }
}
}
