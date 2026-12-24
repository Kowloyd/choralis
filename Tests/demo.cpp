// choralis_demo <outdir> : renders three original multi-track demos with factory presets (32-bit float WAV)
#include <cstdio>
#include <cstring>
#include <string>
#include "../Source/Core/ChoralisEngine.h"
#include "../Source/Core/Presets/Patch.h"
using namespace choralis;
struct Note { double beat, len; int n, v; };
struct Track { const char* preset; float db; std::vector<Note> notes; int solo = -1, porta = -1; std::vector<std::array<double, 2>> expr = {}; const Patch* patch = nullptr; };
static constexpr double SR = 48000;
static void render (const Track& t, double bpm, double sec, std::vector<float>& L, std::vector<float>& R, double at = 0) {
    int id = -1; for (int i = 0; i < factoryCount(); ++i) if (std::string (factoryInfo (i).name) == t.preset) id = i;
    if (id < 0 && ! t.patch) { std::printf ("missing preset %s\n", t.preset); std::exit (1); }
    Patch p = t.patch ? *t.patch : factoryPatch (id); if (t.solo >= 0) for (int k = 0; k < 4; ++k) p.v[(size_t) secParam (k, S::Enable)] = k == t.solo; if (t.porta >= 0) for (int k = 0; k < 4; ++k) p.v[(size_t) secParam (k, S::LgPortaOn)] = (float) t.porta; ChoralisEngine e; e.prepare (SR); std::vector<std::pair<long, MidiEvent>> ev; const double spb = 60 / bpm * SR;
    for (auto& n : t.notes) { ev.push_back ({ (long) (n.beat * spb), { 0, 0x90, (uint8_t) n.n, (uint8_t) n.v } }); ev.push_back ({ (long) ((n.beat + n.len) * spb) - 1, { 0, 0x80, (uint8_t) n.n, 0 } }); }
    for (auto& x : t.expr) ev.push_back ({ (long) (x[0] * spb), { 0, 0xB0, 11, (uint8_t) x[1] } });
    std::stable_sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    const long N = (long) (sec * SR), o = (long) (at * SR); const size_t need = (size_t) (o + N); if (L.size() < need) { L.resize (need); R.resize (need); }
    const float g = std::pow (10.0f, t.db / 20); size_t q = 0; float a[256], b[256];
    for (long pos = 0; pos < N; pos += 256) { MidiEvent m[64]; int k = 0; const int n = (int) std::min (256L, N - pos); while (q < ev.size() && ev[q].first < pos + n && k < 64) { m[k] = ev[q].second; m[k++].offset = (int) std::max (0L, ev[q].first - pos); ++q; }
        e.process (a, b, n, p.v.data(), p.mod, m, k, { bpm, (double) pos / spb, true, true });
        for (int i = 0; i < n; ++i) { const float f = (float) std::min (1.0, (double) (N - pos - i) / (1.5 * SR)); L[(size_t) (o + pos + i)] += a[i] * g * f; R[(size_t) (o + pos + i)] += b[i] * g * f; } }
}
static void write (const std::string& path, std::vector<float>& L, std::vector<float>& R) {
    float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max (pk, std::max (std::fabs (L[i]), std::fabs (R[i]))); const float g = 0.84f / pk;
    FILE* f = std::fopen (path.c_str(), "wb"); auto u = [&] (uint32_t x, size_t n) { std::fwrite (&x, n, 1, f); }; const uint32_t n = (uint32_t) L.size() * 8; std::fwrite ("RIFF", 1, 4, f); u (36 + n, 4); std::fwrite ("WAVEfmt ", 1, 8, f); u (16, 4); u (3, 2); u (2, 2); u (48000, 4); u (384000, 4); u (8, 2); u (32, 2); std::fwrite ("data", 1, 4, f); u (n, 4);
    for (size_t i = 0; i < L.size(); ++i) { const float x[2] = { L[i] * g, R[i] * g }; std::fwrite (x, 4, 2, f); } std::fclose (f); std::printf ("%s %.1f s, mix peak before normalising %.2f\n", path.c_str(), (double) L.size() / SR, pk);
}
static void chords (Track& t, double from, double len, std::initializer_list<std::initializer_list<int>> c, int v) { for (auto& h : c) { for (int n : h) t.notes.push_back ({ from, len, n, v }); from += len; } }
int main (int c, char** v) {
    const std::string d = c > 1 ? std::string (v[1]) + "/" : "";
    if (c > 2 && std::string (v[2]) == "seq") {
        auto id = [] (int s, int q) { return (size_t) secParam (s, q); }; auto lane = [&] (Patch& p, int s, int f, std::initializer_list<float> x) { for (int j = 0; j < kSteps; ++j) p.v[id (s, stepId (j, f))] = *(x.begin() + j % (int) x.size()); };
        auto all = [&] (Patch& p, int q, float x) { for (int s = 0; s < 4; ++s) p.v[id (s, q)] = x; }; auto pre = [] (const char* n) { for (int i = 0; i < factoryCount(); ++i) if (std::string (factoryInfo (i).name) == n) return factoryPatch (i); std::exit (1); };
        std::vector<float> L, R; const double bpm = 92, bar = 240 / bpm;
        // A: held chords. The sequencer plays no notes, it only shapes dynamics, breath and vowels.
        Patch a = pre ("Concert Choir AH"); all (a, S::Artic, 0); all (a, S::SqOn, 1); all (a, S::SqNotes, 0); all (a, S::SqRate, 6); all (a, S::VowSeq, 1); all (a, S::SqBreath, 0.95f); all (a, S::SqDyn, 1); all (a, S::SqBright, 0.8f); all (a, S::SqSmooth, 130); all (a, S::ArtTime, 200);
        for (int s = 0; s < 4; ++s) { lane (a, s, StDyn, { .45f, .55f, .68f, .8f, .92f, 1, .9f, .55f, .5f, .62f, .75f, .9f, 1, .8f, .6f, .5f }); lane (a, s, StVowel, { 4, 3.7f, 3.4f, 3, .8f, .2f, 0, 0, 3, 3, 1.6f, 1, .3f, 0, 3, 4 }); lane (a, s, StBreath, { 0, 0, 0, 0, 0, 0, .1f, 1, 0, 0, 0, 0, 0, 0, .15f, 1 }); lane (a, s, StBright, { -.6f, -.4f, -.2f, 0, .4f, .8f, .4f, 0, -.4f, 0, .2f, .5f, .9f, .3f, -.2f, -.6f }); }
        Track ta { "", 0, {} }; chords (ta, 0, 8, { { 45, 57, 64, 72 }, { 41, 57, 65, 72 }, { 43, 59, 62, 74 } }, 100); ta.patch = &a; render (ta, bpm, bar * 6 + 2, L, R, 0);
        // B: independent rhythm in every section (accent, rest, gate, vowels), breath on the off-beats
        Patch b = pre ("Marcato Tutti"); all (b, S::SqOn, 1); all (b, S::SqRate, 8); all (b, S::VowSeq, 1); all (b, S::Artic, 0); all (b, S::ArtTime, 30); all (b, S::SqDyn, 0.8f); all (b, S::SqBreath, 1); all (b, S::SqSmooth, 15); all (b, S::A1, 0.035f); all (b, S::R1, 0.22f); all (b, S::BrEnv, 0.2f); all (b, S::HumTime, 30); all (b, S::SqStepLen, 0.75f);
        lane (b, 3, StOn, { 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 1 }); lane (b, 3, StPitch, { 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 7, 12 }); lane (b, 3, StVowel, { 3, 3, 3, 3, 3, 3, 0, 0, 3, 3, 3, 3, 3, 3, 0, 0 });
        lane (b, 2, StOn, { 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0 }); lane (b, 2, StVowel, { 0, 0, 0, 0, 1, 1 }); lane (b, 1, StOn, { 1, 1, 0, 1, 1, 0, 1, 1 }); lane (b, 1, StDyn, { 1, .55f, .5f, .85f, .55f, .5f, .9f, .5f }); lane (b, 1, StVowel, { 0, 0, 0, 2, 2, 2, 0, 0 });
        lane (b, 0, StOn, { 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 1 }); lane (b, 0, StAccent, { 0, 0, 0, 0, 1 }); lane (b, 0, StBreath, { 0, 0, 0, 0, 0, 0, 0, .9f, 0, 0, 0, 0, 0, .9f, 0, 0 }); lane (b, 2, StBreath, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0 });
        Track tb { "", 0, {} }; chords (tb, 0, 8, { { 45, 57, 64, 72 }, { 41, 57, 65, 72 }, { 43, 59, 62, 74 } }, 104); tb.patch = &b; render (tb, bpm, bar * 6 + 1.5, L, R, bar * 6);
        // C: both ideas together under a free melody
        chords (ta, 24, 8, { { 45, 57, 64, 72 } }, 100); Track tc { "", -1, {} }; chords (tc, 0, 8, { { 45, 57, 64, 72 }, { 41, 57, 65, 72 }, { 43, 59, 62, 74 }, { 45, 57, 64, 72 } }, 108); tc.patch = &b; render (tc, bpm, bar * 8 + 1.5, L, R, bar * 12); ta.db = -4; render (ta, bpm, bar * 8 + 3, L, R, bar * 12);
        Track m { "Expressive Legato", 1, {} }; m.solo = 0; for (auto n : std::initializer_list<Note> { { 4, 2, 76, 96 }, { 6, 1, 79, 96 }, { 7, 1, 77, 92 }, { 8, 3, 76, 100 }, { 11, 1, 72, 92 }, { 12, 3.6, 77, 98 }, { 16, 2, 79, 104 }, { 18, 1, 81, 104 }, { 19, 1, 79, 98 }, { 20, 3.6, 74, 96 }, { 24, 2, 76, 96 }, { 26, 2, 74, 90 }, { 28, 4, 72, 88 } }) { Note q = n; q.len += 0.04; m.notes.push_back (q); } render (m, bpm, bar * 8 + 3, L, R, bar * 12);
        std::printf ("A 0.0  B %.1f  C %.1f\n", bar * 6, bar * 12); write (d + "seq.wav", L, R); return 0; }
    if (c > 2 && std::string (v[2]) == "legato") {   // same phrase: portamento off, then on
        static const double m[][2] = { { 69, 1.5 }, { 72, 0.5 }, { 74, 1 }, { 76, 2 }, { 74, 1 }, { 72, 1 }, { 77, 2 }, { 76, 1 }, { 72, 1 }, { 71, 1 }, { 69, 3 } }; std::vector<float> L, R;
        for (int k = 0; k < 2; ++k) { Track t { "Expressive Legato", 0, {} }; t.solo = 0; t.porta = k; double b = 0; for (auto& n : m) { t.notes.push_back ({ b, n[1] + 0.03, (int) n[0], 92 }); b += n[1]; } for (double q = 0; q < b; q += 0.125) t.expr.push_back ({ q, 84 + 34 * std::sin (3.14159 * q / b) }); render (t, 66, 17.5, L, R, k * 17.5); }
        write (d + "legato.wav", L, R); return 0; }
    { // 0: four-part a cappella piece, one instance per voice, phrased with expression and small timing differences
        struct Line { std::vector<std::array<double, 2>> v; }; static const double st[3] = { 0, 16.4, 33 };
        static const Line ln[3][4] = {
            { { { { 74, 2 }, { 76, 2 }, { 78, 3 }, { 76, 1 }, { 74, 2 }, { 71, 2 }, { 76, 3.4 } } }, { { { 69, 4 }, { 71, 4 }, { 69, 2 }, { 67, 2 }, { 69, 3.4 } } }, { { { 66, 2 }, { 64, 2 }, { 66, 2 }, { 67, 2 }, { 66, 2 }, { 64, 2 }, { 62, 1.5 }, { 61, 1.9 } } }, { { { 50, 2 }, { 49, 2 }, { 47, 2 }, { 43, 2 }, { 42, 2 }, { 40, 2 }, { 45, 3.4 } } } },
            { { { { 78, 2 }, { 81, 2 }, { 83, 3 }, { 81, 1 }, { 79, 2 }, { 78, 2 }, { 76, 3.4 } } }, { { { 74, 2 }, { 73, 2 }, { 74, 4 }, { 71, 2 }, { 74, 2 }, { 73, 3.4 } } }, { { { 66, 2 }, { 69, 2 }, { 67, 2 }, { 69, 2 }, { 67, 2 }, { 69, 2 }, { 64, 3.4 } } }, { { { 47, 2 }, { 42, 2 }, { 43, 2 }, { 50, 2 }, { 52, 2 }, { 54, 2 }, { 45, 3.4 } } } },
            { { { { 74, 4 }, { 71, 2 }, { 74, 2 }, { 71, 2 }, { 73, 2 }, { 74, 5.5 } } }, { { { 71, 2 }, { 69, 2 }, { 67, 2 }, { 66, 2 }, { 67, 4 }, { 66, 5.5 } } }, { { { 62, 4 }, { 64, 2 }, { 62, 4 }, { 64, 2 }, { 57, 5.5 } } }, { { { 43, 2 }, { 42, 2 }, { 40, 2 }, { 47, 2 }, { 43, 2 }, { 45, 2 }, { 38, 5.5 } } } } };
        static const double top[3] = { 104, 124, 92 }; Rng r; r.seed (5); std::vector<float> L, R;
        for (int s = 0; s < 4; ++s) for (int part = 0; part < 2; ++part) { Track t { part ? "Concert Choir OO" : "Concert Choir AH", part ? 0.0f : -1.0f, {} }; t.solo = s;
            for (int ph = part ? 2 : 0; ph < (part ? 3 : 2); ++ph) { double b = st[ph]; double len = 0; for (auto& n : ln[ph][s].v) len += n[1]; for (auto& n : ln[ph][s].v) { const double j = 0.02 * r.uni() + 0.012 * s; t.notes.push_back ({ b + j, n[1] + (b + n[1] < st[ph] + len - 0.01 ? 0.05 : -0.05 * r.uni()), (int) n[0], 88 + (int) (r.bi() * 6) }); b += n[1]; }
                for (double q = 0; q <= len; q += 0.125) { const double x = q / len; t.expr.push_back ({ st[ph] + q, 76 + (top[ph] - 76) * std::pow (std::sin (3.14159 * std::pow (x, 1.15)), 1.2) - (x > 0.8 ? 14 * (x - 0.8) / 0.2 : 0) }); } }
            render (t, 58, 57, L, R); }
        write (d + "0.wav", L, R); if (c > 2) return 0; }
    { // 1: cinematic arrangement in D minor, 76 bpm
        Track pad { "Aurora Veil", -5, {} }, bass { "Orthodox Basses", -6, {} }, epic { "Titan Hall AH", -2, {} }, ost { "Ostinato Of Fate", -9, {} }, sop { "Alpine Sopranos", -4, {} };
        chords (pad, 0, 4, { { 57, 62, 65, 74 }, { 58, 62, 65, 74 }, { 57, 60, 65, 72 }, { 55, 60, 64, 72 } }, 84); chords (pad, 48, 4, { { 57, 62, 65, 74 }, { 58, 62, 67, 74 } }, 80); chords (pad, 56, 8, { { 57, 62, 66, 74 } }, 78);
        chords (bass, 8, 4, { { 41, 48 }, { 36, 43 }, { 38, 45 }, { 34, 41 }, { 41, 48 }, { 36, 43 }, { 38, 45 }, { 34, 46 }, { 43, 50 }, { 45, 52 } }, 100); chords (bass, 56, 8, { { 38, 45 } }, 84);
        chords (epic, 16, 4, { { 50, 57, 65, 74 }, { 46, 58, 65, 74 }, { 53, 57, 65, 77 }, { 48, 55, 64, 76 }, { 50, 57, 69, 77 }, { 46, 62, 70, 77 }, { 43, 58, 67, 79 }, { 45, 57, 64, 73 } }, 112);
        for (int b = 0; b < 4; ++b) { static const int r[] = { 62, 58, 65, 60 }; ost.notes.push_back ({ 32.0 + 4 * b - (b > 1 ? 0 : 0), 3.95, b == 2 ? 55 : b == 3 ? 57 : r[b], 100 }); }
        for (auto n : std::initializer_list<Note> { { 8, 3, 77, 84 }, { 11, 1, 76, 80 }, { 12, 3, 76, 84 }, { 15, 1, 72, 80 }, { 32, 2, 81, 104 }, { 34, 1, 79, 96 }, { 35, 1, 77, 96 }, { 36, 3, 77, 104 }, { 39, 1, 81, 100 }, { 40, 2, 82, 110 }, { 42, 2, 79, 104 }, { 44, 3, 81, 112 }, { 48, 3, 77, 84 }, { 51, 1, 76, 80 }, { 52, 4, 74, 80 }, { 56, 7, 78, 74 } }) { Note m = n; m.len += 0.05; sop.notes.push_back (m); }
        std::vector<float> L, R; for (auto* t : { &pad, &bass, &epic, &ost, &sop }) render (*t, 76, 57, L, R); write (d + "1.wav", L, R); }
    { // 2: single-note melody, everything else comes from Auto Harmony
        Track t { "Auto SATB Minor", 0, {} }; double b = 0; static const double m[][2] = { { 69, 2 }, { 71, 1 }, { 72, 1 }, { 74, 2 }, { 72, 2 }, { 71, 1 }, { 69, 1 }, { 67, 2 }, { 69, 4 }, { 72, 2 }, { 74, 1 }, { 76, 1 }, { 77, 2 }, { 76, 2 }, { 74, 1 }, { 72, 1 }, { 71, 2 }, { 69, 5 } };
        for (auto& n : m) { t.notes.push_back ({ b, n[1] + 0.04, (int) n[0], 92 }); b += n[1]; } std::vector<float> L, R; render (t, 72, 34, L, R); write (d + "2.wav", L, R); }
    { // 3: tour of characters, one preset after another
        static const struct { const char* n; int kind; } s[] = { { "Concert Choir OO", 0 }, { "Opera Chorus", 0 }, { "Bulgarian Fire", 1 }, { "Monk Hum", 2 }, { "Legion March", 3 }, { "Pearl Arpeggio", 4 }, { "Black Mass Drone", 2 }, { "Shimmer Psalm", 0 }, { "Vowel Sequencer X", 3 }, { "Hocket Engine", 4 }, { "Solar Wind", 4 } };
        std::vector<float> L, R; double at = 0; for (auto& q : s) { Track t { q.n, 0, {} };
            if (q.kind == 0) chords (t, 0, 3, { { 48, 60, 67, 76 }, { 45, 60, 69, 76 }, { 41, 60, 69, 77 }, { 43, 59, 67, 74 } }, 96); else if (q.kind == 1) chords (t, 0, 1.5, { { 69, 76 }, { 71, 76 }, { 72, 76 }, { 74, 79 }, { 72, 76 }, { 71, 74 }, { 69, 76 }, { 69, 81 } }, 104); else if (q.kind == 2) chords (t, 0, 6, { { 41, 48, 57 }, { 38, 45, 57 } }, 100); else if (q.kind == 3) chords (t, 0, 6, { { 50, 57, 62, 69 }, { 46, 58, 65, 70 } }, 106); else chords (t, 0, 6, { { 48, 55, 64, 71 }, { 45, 57, 64, 72 } }, 96);
            render (t, 96, 9.5, L, R, at); std::printf ("%4.1f s  %s\n", at, q.n); at += 8; } write (d + "3.wav", L, R); }
}
