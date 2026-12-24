#include "ChoralisEngine.h"
namespace choralis {
struct ChoralisEngine::Impl {
    double sr = 48000; int chunk = 32; VocalSection sec[4]; SectionPerformer perf[4]; HarmonyEngine har; DelayDSP delay; LushBigReverbDSP reverb; OutputStage out; ChoirAnimator anim; ChoirEvolutionEngine evo;
    Expression ex; float exprT = 1; ParamArray eff {}; double now = 0, freeHost = 0, freeInt = 0, seconds = 0; bool sustain = false; bool keyDown[17][128] = {}, sus[17][128] = {}; float cfg[24] = {}; float duck = 1; int duckHold = 0; uint32_t evoRun = 1; bool sounding = false;
    float sL[4][kMaxChunk], sR[4][kMaxChunk], dry[2][kMaxChunk], rv[2][kMaxChunk], dl[2][kMaxChunk], t1[2][kMaxChunk], t2[2][kMaxChunk]; int singers = 4;
    SectionContext ctx[4];

    const float* sp (int s) const { return eff.data() + secParam (s, 0); }
    void makeContexts (double bpm) { for (int s = 0; s < 4; ++s) { auto& c = ctx[s]; c.p = sp (s); c.g = eff.data(); c.ex = &ex; c.sr = (float) sr; c.bpm = bpm; c.section = s; c.time = seconds; c.ch = characterProfile ((int) c.p[S::Character]); } }
    void publish (bool onEvent) {              // allocator result -> performers
        SectionPerformer::Held b[4][HarmonyEngine::kMax], all[HarmonyEngine::kMax]; int n[4] = {}, na = 0;
        for (int i = 0; i < har.count(); ++i) { const auto& o = har.note (i); const SectionPerformer::Held h { o.out, o.ch, o.key, o.vel, ! o.generated && o.start == now }; b[o.sec][n[o.sec]++] = h; all[na++] = h; }
        for (int s = 0; s < 4; ++s) perf[s].setNotes (b[s], n[s], all, na, onEvent, sec[s], ctx[s]);
    }
    void keyOn (int ch, int k, int v) { if (har.keys() == 0 && ! sounding) evo.restart (eff[G::EvRand] > 0.001f ? ++evoRun : 1u); const float* p[4] = { sp (0), sp (1), sp (2), sp (3) }; keyDown[ch][k] = true; sus[ch][k] = false; har.keyOn (k, ch, (float) v / 127.0f, now, eff.data(), p); publish (true); }
    void keyOff (int ch, int k) { keyDown[ch][k] = false; if (sustain) { sus[ch][k] = true; return; } const float* p[4] = { sp (0), sp (1), sp (2), sp (3) }; har.keyOff (k, ch, now, eff.data(), p); publish (false); }
    void panic (bool hard) { har.clearKeys(); std::memset (keyDown, 0, sizeof keyDown); std::memset (sus, 0, sizeof sus); sustain = false; publish (false); for (auto& s : sec) { if (hard) s.kill(); else s.allNotesOff(); } }
    void midi (const MidiEvent& e) {
        const int ch = (e.status & 15) + 1, t = e.status & 0xF0; const float v = (float) e.d2 / 127.0f;
        switch (t) {
            case 0x90: if (e.d2) { keyOn (ch, e.d1 & 127, e.d2); break; } [[fallthrough]];
            case 0x80: keyOff (ch, e.d1 & 127); break;
            case 0xE0: { const float b = ((float) ((e.d2 << 7) | e.d1) - 8192) / 8192.0f; ex.bend[ch] = b; if (eff[G::MpeOn] < 0.5f) ex.bend[1] = b; break; }
            case 0xD0: ex.pressure[ch] = (float) e.d1 / 127.0f; if (eff[G::MpeOn] < 0.5f) ex.pressure[1] = ex.pressure[ch]; break;
            case 0xA0: ex.poly[e.d1 & 127] = v; break;
            case 0xB0:
                if (e.d1 == 1) ex.wheel = v; else if (e.d1 == 11) exprT = v * v;
                else if (e.d1 == 74) { ex.timbre[ch] = v; if (eff[G::MpeOn] < 0.5f) ex.timbre[1] = v; }
                else if (e.d1 == 64) { const bool on = e.d2 >= 64; if (sustain && ! on) { sustain = false; for (int c = 1; c < 17; ++c) for (int k = 0; k < 128; ++k) if (sus[c][k]) { sus[c][k] = false; keyOff (c, k); } } sustain = on; }
                else if (e.d1 == 120) panic (true); else if (e.d1 == 123) panic (false);
                else if (e.d1 == 121) { ex = Expression(); exprT = 1; }
                break;
            default: break;
        }
        if (t == 0x80 || (t == 0x90 && e.d2 == 0)) ex.poly[e.d1 & 127] = 0;
    }
    void watchConfig() {                       // re-allocate held notes when harmony or range settings change
        float c[24]; for (int i = 0; i < 12; ++i) c[i] = eff[(size_t) (G::HarMode + i)]; for (int s = 0; s < 4; ++s) for (int j = 0; j < 3; ++j) c[12 + s * 3 + j] = sp (s)[j == 0 ? S::RangeLo : j == 1 ? S::RangeHi : S::Enable];
        if (std::memcmp (c, cfg, sizeof c) != 0) { std::memcpy (cfg, c, sizeof c); const float* p[4] = { sp (0), sp (1), sp (2), sp (3) }; if (har.keys()) { har.refresh (now, eff.data(), p); publish (true); } }
    }
};
static_assert (G::NotePrio - G::HarMode < 12);

ChoralisEngine::ChoralisEngine() : d (std::make_unique<Impl>()) { paramTable(); }
ChoralisEngine::~ChoralisEngine() = default;
void ChoralisEngine::prepare (double sr) {
    d->sr = sr; d->chunk = sr < 60000 ? 32 : sr < 120000 ? 64 : 128; for (int s = 0; s < 4; ++s) { d->sec[s].prepare (sr, s); d->perf[s].prepare (s); }
    d->delay.prepare (sr); d->reverb.prepare (sr); d->out.prepare (sr); reset();
}
void ChoralisEngine::reset() {
    for (int s = 0; s < 4; ++s) { d->sec[s].reset(); d->perf[s].reset(); } d->har.reset(); d->delay.reset(); d->reverb.reset(); d->out.prepare (d->sr); d->anim.reset(); d->evo.restart (1); d->ex = Expression(); d->exprT = 1; d->freeHost = d->freeInt = 0; d->sustain = false;
    std::memset (d->keyDown, 0, sizeof d->keyDown); std::memset (d->sus, 0, sizeof d->sus); d->duck = 1; d->duckHold = 0;
}
void ChoralisEngine::process (float* L, float* R, int total, const float* base, const ModSlots& slots, const MidiEvent* ev, int nEv, const Transport& tr) {
    const ScopedFlushDenormals fz; Impl& m = *d; const double bpm = tr.valid && tr.bpm > 1 ? tr.bpm : base[G::IntBpm]; const double sr = m.sr;
    float srcs[kModSources] = {}; for (int i = 0; i < 8; ++i) srcs[1 + i] = base[G::Macro1 + i];
    float at = 0; for (float a : m.ex.poly) at = std::max (at, a); srcs[9] = m.ex.wheel; srcs[10] = m.ex.pressure[1]; srcs[11] = m.exprT; srcs[12] = m.ex.timbre[1]; srcs[13] = at;
    std::copy (base, base + kParams, m.eff.begin()); ModulationMatrix::apply (slots, srcs, base, m.eff.data()); const float* g = m.eff.data();
    if (duckReq.exchange (false, std::memory_order_relaxed)) m.duckHold = (int) (0.03 * sr);
    m.makeContexts (bpm); m.watchConfig();
    ClockView host { tr.ppq, bpm / 60 / sr, tr.valid && tr.playing }, in { m.freeInt, g[G::IntBpm] / 60 / sr, false };
    int pos = 0, e = 0; float pl[4] = {}, ol = 0, orr = 0; const double nowBlock = m.now;
    while (pos < total) {
        m.now = nowBlock + pos / sr; m.makeContexts (bpm);
        while (e < nEv && ev[e].offset <= pos) m.midi (ev[e++]);
        host.ppq = host.locked ? tr.ppq + pos * host.perSample : m.freeHost; in.ppq = m.freeInt;
        int n = std::min (m.chunk, total - pos); if (e < nEv) n = std::min (n, std::max (1, ev[e].offset - pos));
        for (int s = 0; s < 4; ++s) n = std::min (n, std::max (1, m.perf[s].tick (m.sec[s], m.ctx[s], host, in)));
        // ensemble resource management: total singers never exceed kSingerBudget
        int act[4], na = 0, demand = 0; for (int s = 0; s < 4; ++s) { act[s] = m.sec[s].activeVoices(); na += act[s]; demand += act[s] << (int) m.sp (s)[S::Ensemble]; }
        int cap = 16; while (cap > 1 && na * cap > kSingerBudget && demand > kSingerBudget) cap >>= 1; m.sounding = na > 0;
        const double dt = n / sr; m.seconds += dt; m.anim.advance (g, dt, host.ppq, host.locked); m.evo.advance (g, dt); m.ex.expr += (m.exprT - m.ex.expr) * slewCoef (0.012f, (float) n, (float) sr);
        std::memset (m.dry, 0, sizeof m.dry); std::memset (m.rv, 0, sizeof m.rv); std::memset (m.dl, 0, sizeof m.dl); int singers = 0;
        for (int s = 0; s < 4; ++s) {
            Motion mo; m.anim.apply (g, s, mo); m.evo.apply (g, s, mo); auto& c = m.ctx[s]; const float* p = c.p; c.n = n; c.time = m.seconds; c.singers = std::min (cap, 1 << (int) p[S::Ensemble]); singers += act[s] * c.singers;
            c.mVowel = mo.vowel; c.mPitchCt = mo.pitchCt; c.mForm = mo.form; c.mBreath = mo.breath; c.mEns = mo.ens; c.mSpec = mo.spec; c.mHarm = mo.harm;
            const float sa = p[S::SqOn] > 0.5f && m.perf[s].currentStep() >= 0 ? p[S::VowSeq] : 0, k = slewCoef (p[S::ArtTime] * 0.0004f, (float) n, (float) sr); c.seqVowel += (m.perf[s].vowel - c.seqVowel) * k; c.seqVowelAmt += (sa - c.seqVowelAmt) * k;
            const bool run = p[S::SqOn] > 0.5f && m.perf[s].currentStep() >= 0; const float ls = slewCoef (p[S::SqSmooth] * 0.0004f, (float) n, (float) sr); const auto& pf = m.perf[s];
            { // breath swells in and out over a natural time, slightly different in each section, however short the step is
                static const float lag[4] = { 1.0f, 1.35f, 0.85f, 1.6f }; const float t = run ? pf.breath * p[S::SqBreath] : 0.0f, a = lag[s] * (t > c.seqBreath ? 0.055f : 0.10f); c.seqBreath += (t - c.seqBreath) * std::min (ls, slewCoef (a, (float) n, (float) sr)); }
            c.seqDyn += ((run ? lerp (1.0f, pf.dyn * pf.dyn, p[S::SqDyn]) : 1.0f) - c.seqDyn) * ls; c.seqBright += ((run ? pf.bright * p[S::SqBright] : 0.0f) - c.seqBright) * ls;
            m.sec[s].render (c, m.sL[s], m.sR[s], mo.gain, mo.pan, mo.tex); m.perf[s].advance (n);
            const float rs = p[S::RevSend], ds = p[S::DlySend]; float pk = 0;
            for (int i = 0; i < n; ++i) { const float a = m.sL[s][i], b = m.sR[s][i]; pk = std::max (pk, std::fabs (a) + std::fabs (b)); m.dry[0][i] += a; m.dry[1][i] += b; }
            float& r0 = sendR[s]; float& d0 = sendD[s]; const float dr = (rs - r0) / (float) n * 0.2f, dd = (ds - d0) / (float) n * 0.2f;
            for (int i = 0; i < n; ++i) { r0 += dr; d0 += dd; m.rv[0][i] += m.sL[s][i] * r0; m.rv[1][i] += m.sR[s][i] * r0; m.dl[0][i] += m.sL[s][i] * d0; m.dl[1][i] += m.sR[s][i] * d0; }
            pl[s] = std::max (pl[s], pk);
        }
        const int route = (int) g[G::FxRoute];
        if (route == 2) { m.reverb.process (m.rv[0], m.rv[1], m.t2[0], m.t2[1], n, g); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) m.dl[c][i] += m.t2[c][i] * 0.5f; m.delay.process (m.dl[0], m.dl[1], m.t1[0], m.t1[1], n, g, bpm); }
        else { m.delay.process (m.dl[0], m.dl[1], m.t1[0], m.t1[1], n, g, bpm); if (route == 1) for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) m.rv[c][i] += m.t1[c][i] * 0.8f; m.reverb.process (m.rv[0], m.rv[1], m.t2[0], m.t2[1], n, g); }
        const float dT = m.duckHold > 0 ? 0.0f : 1.0f; m.duckHold -= n; const float d1 = m.duck + clampf (dT - m.duck, -(float) (dt / 0.004), (float) (dt / 0.06)), ds2 = (d1 - m.duck) / (float) n; float* oL = L + pos; float* oR = R + pos;
        for (int i = 0; i < n; ++i) { m.duck += ds2; oL[i] = (m.dry[0][i] + m.t1[0][i] + m.t2[0][i]) * m.duck; oR[i] = (m.dry[1][i] + m.t1[1][i] + m.t2[1][i]) * m.duck; }
        m.duck = d1;
        if (! m.out.process (oL, oR, n, dbToGain (g[G::MasterVol]), g[G::Limiter] > 0.5f)) { for (auto& s : m.sec) s.reset(); m.delay.reset(); m.reverb.reset(); ++stat.resets; }
        for (int i = 0; i < n; ++i) { ol = std::max (ol, std::fabs (oL[i])); orr = std::max (orr, std::fabs (oR[i])); }
        m.freeHost += n * host.perSample; m.freeInt += n * in.perSample; pos += n; stat.singers.store (singers, std::memory_order_relaxed);
    }
    m.now = nowBlock + total / sr; if (host.locked) m.freeHost = tr.ppq + total * host.perSample;
    int nv = 0; for (int s = 0; s < 4; ++s) { nv += m.sec[s].activeVoices(); stat.level[s] = pl[s]; stat.step[s] = m.perf[s].currentStep(); int nt = -1; for (int i = 0; i < m.har.count(); ++i) if (m.har.note (i).sec == s) nt = std::max (nt, m.har.note (i).out); stat.note[s] = nt; }
    stat.voices = nv; stat.outL = ol; stat.outR = orr; const auto& c = m.har.currentChord(); const bool k = m.har.keys() > 0; stat.chordRoot = k ? c.root : -1; stat.chordType = c.type; stat.chordBass = c.bass;
}
}
