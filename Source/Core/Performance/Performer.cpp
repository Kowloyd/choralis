#include "Performer.h"
namespace choralis {
void SectionPerformer::play (VocalSection& v, const SectionContext& c, NoteSpec s, int len) {
    s.note = std::clamp (s.note, 0, 127); v.noteOn (s, c);
    for (int i = 0; i < nSnd; ++i) if (snd[i].note == s.note) { snd[i].off = len; return; }
    if (nSnd < kMax) snd[nSnd++] = { s.note, len };
}
void SectionPerformer::stopAll (VocalSection& v) { for (int i = 0; i < nSnd; ++i) v.noteOff (snd[i].note); nSnd = 0; }
void SectionPerformer::stopAllBut (VocalSection& v, const int* keep, int n) {
    int w = 0; for (int i = 0; i < nSnd; ++i) { bool k = false; for (int j = 0; j < n; ++j) k |= keep[j] == snd[i].note; if (k) snd[w++] = snd[i]; else v.noteOff (snd[i].note); } nSnd = w;
}
void SectionPerformer::direct (VocalSection& v, const SectionContext& c, bool ev) {           // note-ons first, so Legato sees the overlap
    int keep[kMax], k = 0;
    for (int i = 0; i < nBase; ++i) { keep[k++] = base[i].note; bool on = false; for (int j = 0; j < nSnd; ++j) on |= snd[j].note == base[i].note; if (! on || (ev && base[i].struck)) play (v, c, { base[i].note, base[i].vel, base[i].ch, base[i].src }, 1 << 30); }
    stopAllBut (v, keep, k);
}
void SectionPerformer::setNotes (const Held* b, int nb, const Held* ch, int nc, bool onEvent, VocalSection& v, const SectionContext& c) {
    const float* p = c.p; const bool arp = p[S::ArOn] > 0.5f, hold = arp && p[S::ArHold] > 0.5f, latch = arp && p[S::ArLatch] > 0.5f; const bool wasEmpty = nBase == 0 && nChord == 0;
    nb = std::min (nb, kMax); nc = std::min (nc, kMax);
    auto merge = [] (Held* d, int& n, const Held* s, int ns) { for (int i = 0; i < ns; ++i) { bool f = false; for (int j = 0; j < n; ++j) f |= d[j].note == s[i].note; if (! f && n < kMax) d[n++] = s[i]; } };
    if (hold) { merge (base, nBase, b, nb); merge (chord, nChord, ch, nc); }
    else if (! latch || onEvent) { std::copy (b, b + nb, base); nBase = nb; std::copy (ch, ch + nc, chord); nChord = nc; }
    const bool seq = p[S::SqOn] > 0.5f && p[S::SqNotes] > 0.5f;
    if (onEvent && wasEmpty && p[S::SqReset] > 0.5f) { seqC.reset(); seqBase = INT64_MIN; }
    if (! arp && ! seq) { 
        direct (v, c, onEvent); mode = 0; return;
    }
    if (nBase == 0 && nChord == 0) { stopAll (v); return; }
    if (onEvent && wasEmpty) { if (p[S::ArRetrig] > 0.5f) arpN = 0; arpStart = true; }
}
int64_t SectionPerformer::orderedStep (int64_t k, int len, const float* p) const {
    auto mod = [] (int64_t a, int64_t m) { return ((a % m) + m) % m; };
    switch ((int) p[S::SqOrder]) {
        case 1: return len - 1 - mod (k, len);
        case 2: { if (len < 2) return 0; const int64_t q = mod (k, 2 * len - 2); return q < len ? q : 2 * len - 2 - q; }
        case 3: return (int64_t) (hash01 (seed, (uint32_t) k) * (float) len) % len;
        case 4: return std::clamp ((int) p[stepId ((int) mod (k, len), StOrder)] - 1, 0, kSteps - 1);
        default: return mod (k, len);
    }
}
void SectionPerformer::arpStep (VocalSection& v, const SectionContext& c, int64_t k, int len, int tr, float vm, bool mute) {
    const float* p = c.p; const bool full = p[S::ArSrc] > 0.5f; const Held* src = full ? chord : base; int n = full ? nChord : nBase; if (n == 0 || mute) return;
    Held s[kMax]; std::copy (src, src + n, s); const int md = (int) p[S::ArMode];
    // Full-chord source: fold every chord tone into this section's register.
    if (full) { const int lo = std::min ((int) p[S::RangeLo], (int) p[S::RangeHi]), hi = std::max ((int) p[S::RangeHi], lo + 12); for (int i = 0; i < n; ++i) { while (s[i].note > hi) s[i].note -= 12; while (s[i].note < lo) s[i].note += 12; } }
    if (md != 5) std::sort (s, s + n, [] (const Held& a, const Held& b) { return a.note < b.note; });
    if (full) { int w = 0; for (int i = 0; i < n; ++i) { bool dup = false; for (int j = 0; j < w; ++j) dup |= s[j].note == s[i].note; if (! dup) s[w++] = s[i]; } n = w; }
    const int oct = (int) p[S::ArOct], total = n * oct; const float acc = (k & 3) == 0 ? 1 + p[S::ArAccent] * 0.6f : 1 - p[S::ArAccent] * 0.35f;
    auto hit = [&] (int i, int o) { play (v, c, { s[i].note + 12 * o + tr, clampf (s[i].vel * p[S::ArVel] * acc * vm, 0.02f, 1.0f), s[i].ch, s[i].src }, len); };
    if (md == 6) { for (int i = 0; i < n; ++i) hit (i, (int) (k % oct)); return; }
    if (md == 7) { const int span = std::max (2, oct); hit ((int) ((k / span) % n), (int) (k % span)); return; }
    int64_t q = k; int d = (int) p[S::ArDir]; const bool alt = d == 2 && ((k / total) & 1); int pos;
    if (md == 2 || md == 3) { const int per = std::max (1, 2 * total - 2); q = k % per; pos = (int) (q < total ? q : per - q); if (md == 3) pos = total - 1 - pos; }
    else if (md == 4) pos = (int) (rng.next() % (uint32_t) total); else { pos = (int) (q % total); if (md == 1) pos = total - 1 - pos; }
    if (d == 1 || alt) pos = total - 1 - pos;
    hit (pos % n, pos / n);
}
int SectionPerformer::tick (VocalSection& v, const SectionContext& c, const ClockView& host, const ClockView& in) {
    const float* p = c.p; const bool arp = p[S::ArOn] > 0.5f, seq = p[S::SqOn] > 0.5f, notesOn = seq && p[S::SqNotes] > 0.5f; const int m = (arp ? 1 : 0) | (notesOn ? 2 : 0);
    if (m != mode) { if (m == 0) { mode = 0; direct (v, c, false); } else { stopAll (v); arpStart = true; seqC.reset(); seqBase = INT64_MIN; } mode = m; }
    for (int i = 0; i < nSnd;) if (snd[i].off <= 0) { v.noteOff (snd[i].note); snd[i] = snd[--nSnd]; } else ++i;
    int next = 1 << 28; float seqVel = 1; bool seqMute = false;
    if (seq) {
        const ClockView& k = p[S::SqSync] > 0.5f ? host : in; const double div = divisionBeats ((int) p[S::SqRate]); const float sw = p[S::SqSwing]; const bool notes = nBase > 0, run = p[S::SqRun] > 0.5f;
        if (seqBase == INT64_MIN && notes) { seqOff = k.locked ? 0 : k.ppq; if (! k.locked) seqC.reset(); }                                    // free clocks start on the note, host clocks stay on the grid
        const double pos = k.ppq - seqOff; int64_t idx;
        if (! run) { if (stepNow >= 0) { if (notesOn && ! arp) stopAll (v); stepNow = -1; seqC.reset(); } }
        else if (seqC.due (pos, div, sw, idx)) {
            const int len = std::max (1, (int) p[S::SqLen]); if (seqBase == INT64_MIN && notes) seqBase = p[S::SqReset] > 0.5f ? idx : 0;
            const int64_t cnt = idx - (seqBase == INT64_MIN ? 0 : seqBase); const int st = (int) orderedStep (cnt, len, p); auto f = [&] (int x) { return p[stepId (st, x)]; };
            stepNow = st; const bool hit = f (StOn) > 0.5f && rng.uni() < f (StProb) + 1e-6f; transposeNow = (int) (f (StPitch) + p[S::SqTrans]);
            if (hit) { vowel = f (StVowel); breath = f (StBreath); dyn = f (StDyn); bright = f (StBright); }
            const float vm = clampf (f (StVel) * 1.25f * (f (StAccent) > 0.5f ? 1.35f : 1.0f), 0, 1.35f); const double samples = div / std::max (1e-12, k.perSample);
            seqVel = hit ? vm : 0;
            if (hit && notesOn && ! arp && notes) {
                const bool tie = f (StTie) > 0.5f; const int nx = (int) orderedStep (cnt + 1, len, p); const bool nextTie = p[stepId (nx, StTie)] > 0.5f && p[stepId (nx, StOn)] > 0.5f;
                const int L = nextTie ? (int) (samples * 1.5) : std::max (32, (int) (samples * f (StGate) * p[S::SqStepLen])); int keep[kMax], kn = 0;
                if (tie && nSnd > 0) {
                    for (int i = 0; i < nBase; ++i) { const int o = std::clamp (base[i].note + transposeNow, 0, 127); keep[kn++] = o; bool same = false; for (int j = 0; j < nSnd; ++j) if (snd[j].note == o) { snd[j].off = L; same = true; }
                        if (! same) play (v, c, { o, clampf (base[i].vel * vm, 0.02f, 1), base[i].ch, base[i].src, f (StGlide) > 0.5f, true }, L); }
                    stopAllBut (v, keep, kn);
                } else {
                    if (f (StGlide) < 0.5f) stopAll (v);
                    for (int i = 0; i < nBase; ++i) { const int o = std::clamp (base[i].note + transposeNow, 0, 127); keep[kn++] = o; play (v, c, { o, clampf (base[i].vel * vm, 0.02f, 1), base[i].ch, base[i].src, f (StGlide) > 0.5f, false }, L); }
                    stopAllBut (v, keep, kn);
                }
            }
        }
        next = std::min (next, std::max (1, (int) std::ceil (StepClock::toNext (pos, div, sw) / std::max (1e-12, k.perSample))));
        if (stepNow >= 0) { seqVel = p[stepId (stepNow, StVel)] * 1.25f; seqMute = p[stepId (stepNow, StOn)] < 0.5f; }
    } else { stepNow = -1; transposeNow = 0; }
    if (arp && nBase + nChord > 0) {
        const bool sync = p[S::ArSync] > 0.5f; const ClockView& k = sync ? host : in; const double per = k.perSample;
        const double div = sync ? divisionBeats ((int) p[S::ArRate]) : per * c.sr / p[S::ArFree];                        // beats per free-running step
        if (arpStart) { arpStart = false; arpFree = k.ppq; arpC.reset(); }
        const double pos = k.locked ? k.ppq : k.ppq - arpFree; int64_t idx;
        if (arpC.due (pos, div, p[S::ArSwing], idx)) arpStep (v, c, arpN++, std::max (32, (int) (div / std::max (1e-12, per) * p[S::ArGate])), notesOn ? transposeNow : 0, notesOn ? seqVel : 1.0f, notesOn && seqMute);
        next = std::min (next, std::max (1, (int) std::ceil (StepClock::toNext (pos, div, p[S::ArSwing]) / std::max (1e-12, k.perSample))));
    }
    for (int i = 0; i < nSnd; ++i) next = std::min (next, std::max (1, snd[i].off));
    return next;
}
}
