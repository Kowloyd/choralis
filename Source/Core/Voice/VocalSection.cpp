#include "VocalSection.h"
namespace choralis {
void VocalSection::prepare (double sr, int i) {
    idx = i; GlottalSource::get(); tex.prepare (sr); ch.prepare (sr);
    for (int v = 0; v < kVoices; ++v) voices[v].init ((uint32_t) (i * 100 + v + 1));
    reset();
}
void VocalSection::reset() { kill(); tex.reset(); ph.reset(); ch.reset(); lastPitch = -1; gl = gr = enable = 0; profInit = false; }

VocalVoice* VocalSection::choose() {
    VocalVoice* best = nullptr; float bs = 1e9f;
    for (auto& v : voices) {
        if (! v.active) return &v;
        const float s = (v.gate ? 100.0f : 0.0f) + (v.pending ? 200.0f : 0.0f) + v.level * 10 - (float) std::min<uint64_t> (counter - v.age, 1000) * 0.05f;   // released, quiet, old first
        if (s < bs) { bs = s; best = &v; }
    }
    return best;
}

void VocalSection::noteOn (const NoteSpec& s, const SectionContext& c) {
    const float* p = c.p; ++counter;
    static const float beats[] = { 0, 0.25f, 0.5f, 1, 2, 4, 8, 16 }; const int sy = (int) p[S::GlSync];
    const float gt = sy > 0 ? beats[sy] * 60.0f / (float) c.bpm : p[S::GlTime] * 0.001f;
    for (auto& v : voices) if (v.active && ! v.pending && v.spec.note == s.note && (v.gate || v.sinceOff < 0.3f)) { if (! s.tie || ! v.gate) v.retrigger (s.vel); v.spec.ch = s.ch; v.spec.src = s.src; v.age = counter; lastPitch = (float) s.note; return; }
    bool overlap = false; for (auto& v : voices) overlap |= v.active && v.gate;
    if (p[S::LgOn] > 0.5f || s.tie) {
        VocalVoice* m = nullptr;
        for (auto& v : voices) if (v.active && ! v.pending && ((v.gate && (v.held > 0.05f || s.tie)) || (! v.gate && v.sinceOff * 1000 <= p[S::LgOver])) && (! m || v.age > m->age)) m = &v;
        const bool slide = p[S::LgPortaOn] > 0.5f || p[S::GlOn] > 0.5f || s.glide;
        if (m && ! slide) {                                                          // Portamento off: soft crossfade between two notes
            VocalVoice* v = nullptr; for (auto& q : voices) if (! q.active) { v = &q; break; }
            if (v) { v->startFrom (*m, s, c); v->age = counter; m->fadeOut (p[S::LgTime] * 0.0055f); lastPitch = (float) s.note; return; }
        }
        if (m) { m->legatoTo (s, p[S::GlOn] > 0.5f || s.glide ? gt : 0, c); m->age = counter; lastPitch = (float) s.note; return; }
    }
    float from = (float) s.note, gs = 0;
    if ((s.glide || (p[S::GlOn] > 0.5f && (p[S::GlMode] < 0.5f || overlap))) && lastPitch >= 0) { from = (float) s.note + clampf (lastPitch - (float) s.note, -p[S::GlRange], p[S::GlRange]); gs = gt; }
    VocalVoice* v = choose(); v->age = counter; lastPitch = (float) s.note;
    if (v->active) v->stealFor (s, from, gs); else v->start (s, from, gs, c);
}
void VocalSection::noteOff (int note) { for (auto& v : voices) if (v.active && v.gate && v.currentNote() == note) { if (v.pending) { v.pending = false; } v.release(); } }

void VocalSection::render (SectionContext& c, float* L, float* R, float swell, float panMod, float texMod) {
    const int n = c.n; const float nf = (float) n, sr = c.sr; const float* p = c.p;
    std::memset (L, 0, sizeof (float) * (size_t) n); std::memset (R, 0, sizeof (float) * (size_t) n);
    const auto t = characterProfile ((int) p[S::Character]); auto* a = reinterpret_cast<float*> (&prof); auto* b = reinterpret_cast<const float*> (&t);
    const float cc = profInit ? slewCoef (0.04f, nf, sr) : 1.0f; for (size_t i = 0; i < sizeof (prof) / sizeof (float); ++i) a[i] += (b[i] - a[i]) * cc;
    profInit = true; c.ch = prof;
    const float eT = p[S::Enable] > 0.5f ? 1.0f : 0.0f; enable += (eT - enable) * slewCoef (0.012f, nf, sr);
    if (eT < 0.5f && enable < 1e-3f) { enable = 0; kill(); }
    float fl[kMaxChunk] = {}, fr[kMaxChunk] = {}, e2 = 0;
    for (auto& v : voices) if (v.active) { v.render (c, L, R, fl, fr); if (std::fabs (v.env2Out) > std::fabs (e2)) e2 = v.env2Out; }
    CinematicTextureEngine::Params tp { clampf (p[S::TxMix] + texMod + ((int) p[S::Tgt2] == 6 ? e2 : 0.0f), 0, 1), p[S::TxSize], p[S::TxDens], p[S::TxPos], p[S::TxPitch], p[S::TxRand], p[S::TxLayer], p[S::TxMove], p[S::TxFb], p[S::TxSpread] };
    tex.process (fl, fr, L, R, n, tp);
    if (prof.drive > 0.004f) { const float d = 1 + prof.drive * 4, g = 1 / (1 + prof.drive * 1.6f); for (int s = 0; s < n; ++s) { L[s] = lerp (L[s], softClip (L[s] * d) * g, std::min (1.0f, prof.drive * 8)); R[s] = lerp (R[s], softClip (R[s] * d) * g, std::min (1.0f, prof.drive * 8)); } }
    ph.process (L, R, n, sr, { p[S::PhOn] > 0.5f, (int) p[S::PhStages], p[S::PhRate], p[S::PhDepth], p[S::PhFb], p[S::PhMix], p[S::PhWidth], (int) p[S::PhShape], p[S::PhOff] });
    ch.process (L, R, n, sr, { p[S::ChOn] > 0.5f, (int) p[S::ChMode], p[S::ChRate], p[S::ChDepth], p[S::ChDelay], p[S::ChFb], p[S::ChWidth], p[S::ChMix], p[S::ChOff] });
    const float pn = clampf (p[S::Pan] + panMod, -1, 1), g = dbToGain (p[S::Volume]) * swell * c.ex->expr * enable * 1.41421f, k = slewCoef (0.012f, nf, sr);
    const float l1 = gl + (g * std::sqrt (0.5f * (1 - pn)) - gl) * k, r1 = gr + (g * std::sqrt (0.5f * (1 + pn)) - gr) * k, w1 = wS + (p[S::Width] - wS) * k;
    float x = gl, y = gr, w = wS; const float dx = (l1 - gl) / nf, dy = (r1 - gr) / nf, dw = (w1 - wS) / nf;
    for (int s = 0; s < n; ++s) { const float m = 0.5f * (L[s] + R[s]), d = 0.5f * (L[s] - R[s]) * w; L[s] = (m + d) * x; R[s] = (m - d) * y; x += dx; y += dy; w += dw; }
    gl = l1; gr = r1; wS = w1;
}
} // namespace choralis
