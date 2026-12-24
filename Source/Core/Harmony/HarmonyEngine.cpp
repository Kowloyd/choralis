#include "HarmonyEngine.h"
#include <bit>
namespace choralis {
static AllocConfig config (const float* g, const float* const* sec, const std::array<int, 4>& prev) {
    AllocConfig c; c.previous = prev; c.leading = g[G::VoiceLead]; c.crossing = g[G::CrossProt] > 0.5f; c.priority = (int) g[G::NotePrio];
    for (int s = 0; s < 4; ++s) { int lo = (int) sec[s][S::RangeLo], hi = (int) sec[s][S::RangeHi]; if (hi < lo) std::swap (lo, hi); c.range[(size_t) s] = { lo, std::max (hi, lo + 7), sec[s][S::Enable] > 0.5f }; }
    return c;
}
void HarmonyEngine::keyOn (int k, int ch, float v, double now, const float* g, const float* const* sec) {
    for (int i = 0; i < nKeys; ++i) if (keysHeld[i].note == k && keysHeld[i].ch == ch) { keysHeld[i].vel = v; keysHeld[i].t = now; for (int j = 0; j < nOut; ++j) if (out[j].key == k && ! out[j].generated) { out[j].start = now; out[j].vel = v; } return; }
    if (nKeys >= kMax) {                                                          // note priority decides who yields
        int d = 0; for (int i = 1; i < nKeys; ++i) { const int p = (int) g[G::NotePrio]; if (p == 0 ? keysHeld[i].note < keysHeld[d].note : p == 1 ? keysHeld[i].note > keysHeld[d].note : keysHeld[i].t < keysHeld[d].t) d = i; }
        keysHeld[d] = keysHeld[--nKeys];
    }
    keysHeld[nKeys++] = { k, ch, v, now }; rebuild (now, g, sec);
}
void HarmonyEngine::keyOff (int k, int ch, double now, const float* g, const float* const* sec) {
    for (int i = 0; i < nKeys; ++i) if (keysHeld[i].note == k && keysHeld[i].ch == ch) { keysHeld[i] = keysHeld[--nKeys]; break; }
    if (nKeys == 0) { nOut = 0; return; }
    int w = 0; for (int i = 0; i < nOut; ++i) if (out[i].generated || out[i].key != k || out[i].ch != ch) out[w++] = out[i];     // generated voices sustain until a new chord
    nOut = w; (void) now; (void) g; (void) sec;
}
void HarmonyEngine::refresh (double now, const float* g, const float* const* sec) { if (nKeys) rebuild (now, g, sec); }

void HarmonyEngine::rebuild (double now, const float* g, const float* const* sec) {
    const auto cfg = config (g, sec, prev); std::array<Key, kMax> k; std::copy (keysHeld, keysHeld + nKeys, k.begin());
    std::sort (k.begin(), k.begin() + nKeys, [] (const Key& a, const Key& b) { return a.note != b.note ? a.note > b.note : a.ch < b.ch; });
    uint16_t pcs = 0; for (int i = 0; i < nKeys; ++i) pcs = (uint16_t) (pcs | (1 << (k[(size_t) i].note % 12)));
    chord = recogniseChord (pcs, k[(size_t) nKeys - 1].note % 12);
    AllocNote an[SATBVoiceAllocator::kMax]; int as[SATBVoiceAllocator::kMax]; int N = std::min (nKeys, SATBVoiceAllocator::kMax);
    // Above 64 simultaneous keys keep those chosen by note priority (sorted list: High keeps the top, Low the bottom).
    const int off = nKeys > N ? (cfg.priority == 1 ? nKeys - N : 0) : 0;
    ChoirNote old[kMax]; const int nOld = nOut; std::copy (out, out + nOut, old);
    for (int i = 0; i < N; ++i) {
        const Key& q = k[(size_t) (i + off)]; an[i] = { q.note, -1, false };
        for (int j = 0; j < nOld; ++j) if (! old[j].generated && old[j].key == q.note && old[j].ch == q.ch) { an[i].current = old[j].sec; an[i].locked = now - old[j].start > 0.06; }
    }
    SATBVoiceAllocator::assign (an, N, cfg, as); nOut = 0;
    for (int i = 0; i < N; ++i) {
        if (as[i] < 0) continue;
        const Key& q = k[(size_t) (i + off)]; int o = q.note; const auto& r = cfg.range[(size_t) as[i]];
        if (g[G::OctFit] > 0.5f) { while (o > r.hi) o -= 12; while (o < r.lo) o += 12; if (o > r.hi && o - 12 >= 0 && o - r.hi > r.lo - (o - 12)) o -= 12; }
        double st = now; for (int j = 0; j < nOld; ++j) if (old[j].key == q.note && old[j].ch == q.ch && old[j].sec == as[i] && ! old[j].generated) st = old[j].start;
        out[nOut++] = { o, q.note, q.ch, as[i], q.vel, false, st };
    }
    if (g[G::HarMode] > 0.5f) harmonise (now, g, cfg);
    for (int s = 0; s < 4; ++s) { int c = 0, sum = 0; for (int i = 0; i < nOut; ++i) if (out[i].sec == s) { sum += out[i].out; ++c; } if (c) prev[(size_t) s] = sum / c; }
}

// One melody note: choose the diatonic chord a choir arranger would most plausibly put under it.
uint16_t HarmonyEngine::impliedChord (int key, const float* g) {
    const int tonic = (int) g[G::Key]; const uint16_t sc = scaleMask ((int) g[G::Scale], g + G::User0); const int pc = key % 12;
    const uint16_t abs = rotatePcs (sc, tonic); float best = -1e9f; uint16_t bm = (uint16_t) ((1 << pc) | (1 << ((pc + 4) % 12)) | (1 << ((pc + 7) % 12))); int br = pc;
    if (std::popcount (sc) >= 12) { lastRoot = pc; return bm; }                   // chromatic: major triad on the note
    int deg[12], nd = 0; for (int i = 0; i < 12; ++i) if (sc & (1 << i)) deg[nd++] = (tonic + i) % 12;
    if (nd < 5) { lastRoot = pc; return abs; }
    for (int d = 0; d < nd; ++d) {
        const int r = deg[d], t = deg[(d + 2) % nd], f = deg[(d + 4) % nd]; if (pc != r && pc != t && pc != f) continue;
        static const float fn[] = { 3, 1.0f, 0.6f, 2, 2.2f, 1.6f, -1.5f, 0, 0, 0, 0, 0 }; float s = fn[d] + (pc == r ? 0.6f : pc == t ? 0.8f : 0.3f);
        if (lastRoot >= 0) { const int mv = ((r - lastRoot) % 12 + 12) % 12; s += mv == 5 ? 1.2f : mv == 7 ? 0.8f : (mv == 9 || mv == 2) ? 0.6f : mv == 0 ? 0.2f : 0; }     // fourths/fifths and stepwise roots
        if (s > best) { best = s; br = r; bm = (uint16_t) ((1 << r) | (1 << t) | (1 << f)); }
    }
    lastRoot = br; return bm;
}

void HarmonyEngine::harmonise (double now, const float* g, const AllocConfig& cfg) {
    int fixed[4] = { -1, -1, -1, -1 }; bool any = false;
    for (int i = 0; i < nOut; ++i) { int& f = fixed[out[i].sec]; f = f < 0 ? out[i].out : f; any = true; }
    int miss = 0; for (int s = 0; s < 4; ++s) miss += cfg.range[(size_t) s].enabled && fixed[s] < 0;
    if (! any || ! miss) return;
    int hi = 0; for (int i = 0; i < nOut; ++i) hi = std::max (hi, out[i].out);
    uint16_t tones = chord.mask; int root = chord.root; const int voicing = (int) g[G::Voicing];
    if (chord.root < 0 || chord.type == 27) {                                      // single note, interval or power chord: harmonise from the key
        uint16_t have = 0; for (int i = 0; i < nOut; ++i) have = (uint16_t) (have | (1 << (out[i].out % 12)));
        tones = (uint16_t) (impliedChord (hi, g) | have); root = lastRoot;
        const ChordInfo c = recogniseChord (tones, root < 0 ? hi % 12 : root); if (c.root >= 0) { chord = c; root = c.root; }
    } else lastRoot = root;
    uint16_t pool = tones; if (voicing == 4) pool = (uint16_t) (pool | rotatePcs (scaleMask ((int) g[G::Scale], g + G::User0), (int) g[G::Key]));   // clusters may use scale tones
    static const int gaps[6][3] = { { 4, 4, 5 }, { 7, 7, 8 }, { 9, 10, 12 }, { 7, 9, 17 }, { 2, 2, 3 }, { 0, 0, 0 } };
    int gap[3]; for (int i = 0; i < 3; ++i) gap[i] = voicing == 5 ? (int) g[G::CustSA + i] : gaps[voicing][i];
    // Candidates: up to 7 chord tones per missing voice, nearest to the ideal voicing / previous note.
    int cand[4][7], nc[4];
    for (int s = 0; s < 4; ++s) {
        nc[s] = 0; if (! cfg.range[(size_t) s].enabled) { cand[s][nc[s]++] = -1; continue; }
        if (fixed[s] >= 0) { cand[s][nc[s]++] = fixed[s]; continue; }
        int ref = -1, dist = 99; for (int q = 0; q < 4; ++q) if (fixed[q] >= 0 && std::abs (q - s) < dist) { dist = std::abs (q - s); ref = q; }
        int ideal = fixed[ref]; if (ref < s) for (int q = ref; q < s; ++q) ideal -= gap[q]; else for (int q = s; q < ref; ++q) ideal += gap[q];
        const auto& r = cfg.range[(size_t) s]; ideal = std::clamp (ideal, r.lo, r.hi);
        const float w = cfg.previous[(size_t) s] >= 0 ? 0.5f * cfg.leading : 0; const float aim = lerp ((float) ideal, (float) cfg.previous[(size_t) s], w);
        for (int d = 0; d <= 36 && nc[s] < 7; ++d) for (int sg = 0; sg < (d ? 2 : 1) && nc[s] < 7; ++sg) { const int n = (int) std::lround (aim) + (sg ? -d : d); if (n >= r.lo && n <= r.hi && (pool & (1 << (n % 12)))) cand[s][nc[s]++] = n; }
        if (! nc[s]) cand[s][nc[s]++] = -1;
    }
    float best = 1e9f; int pick[4] = { -1, -1, -1, -1 }; const int third1 = (root + 3) % 12, third2 = (root + 4) % 12;
    const uint16_t essential = (uint16_t) (tones & (uint16_t) ~(1 << ((root + 7) % 12)));
    int v[4];
    for (int a = 0; a < nc[0]; ++a) for (int b = 0; b < nc[1]; ++b) for (int c = 0; c < nc[2]; ++c) for (int d = 0; d < nc[3]; ++d) {
        v[0] = cand[0][a]; v[1] = cand[1][b]; v[2] = cand[2][c]; v[3] = cand[3][d];
        float cost = 0; uint16_t have = 0; int last = -1, lastS = 0, thirds = 0;
        for (int s = 0; s < 4 && cost < best; ++s) {
            if (v[s] < 0) continue;
            have = (uint16_t) (have | (1 << (v[s] % 12))); thirds += v[s] % 12 == third1 || v[s] % 12 == third2;
            if (last >= 0) {
                const int iv = last - v[s]; int want = 0; for (int q = lastS; q < s; ++q) want += gap[q];
                if (iv < 0) cost += cfg.crossing ? 60.0f : 4.0f; else if (iv == 0) cost += 7; else if (iv < 3 && s == 3) cost += 3;                // crossing, unison, muddy bass
                cost += 0.35f * std::fabs ((float) (iv - want));
            }
            if (cfg.previous[(size_t) s] >= 0) cost += cfg.leading * 0.5f * (float) std::abs (v[s] - cfg.previous[(size_t) s]);
            last = v[s]; lastS = s;
        }
        cost += 4.5f * (float) std::popcount ((uint16_t) (essential & ~have)) + (thirds > 1 ? 2.5f * (float) (thirds - 1) : 0);
        if (v[3] >= 0 && fixed[3] < 0 && v[3] % 12 != root) cost += voicing == 3 ? 5.0f : 2.2f;                                                        // prefer root in the bass
        for (int p = 0; p < 4; ++p) for (int q = p + 1; q < 4; ++q) {                                                                                  // parallel fifths / octaves
            const int pa = cfg.previous[(size_t) p], pb = cfg.previous[(size_t) q]; if (v[p] < 0 || v[q] < 0 || pa < 0 || pb < 0 || v[p] == pa) continue;
            const int i0 = std::abs (pa - pb) % 12, i1 = std::abs (v[p] - v[q]) % 12; if (i0 == i1 && (i1 == 7 || i1 == 0) && (v[p] - pa) * (v[q] - pb) > 0) cost += 3 * cfg.leading;
        }
        if (cost < best) { best = cost; std::copy (v, v + 4, pick); }
    }
    float vel = 0; int src = 0; for (int i = 0; i < nOut; ++i) if (out[i].vel > vel) { vel = out[i].vel; src = i; }
    const int key = out[src].key;
    for (int s = 0; s < 4 && nOut < kMax; ++s) if (fixed[s] < 0 && pick[s] >= 0) out[nOut++] = { pick[s], key, 1, s, vel * 0.92f, true, now };
}
}
