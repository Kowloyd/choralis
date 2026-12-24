#include "VocalVoice.h"
namespace choralis {

void VocalVoice::start (const NoteSpec& s, float from, float glide, const SectionContext& c) {
    spec = s; active = gate = true; pending = false; held = sinceOff = vowT = vibT = 0; burst = 1; stealG = 1; softIn = softOut = soft = 0; formSlew = 0.012f; formHold = 0;
    env1.kill(); env2.kill(); env1.trigger(); env2.trigger();
    glFrom = from; glTo = (float) s.note; glDur = std::max (0.001f, glide); glT = glide > 0.001f ? 0.0f : 1.0f; glCurve = c.p[S::GlCurve];
    pitch = glT < 1 ? from : glTo;
    const float ht = c.p[S::HumTime] * 0.001f; const float hf = c.p[S::HumForm];
    for (int i = 0; i < 16; ++i) {
        Singer& v = sing[i]; v.ph = rng.next(); v.det = rng.gauss(); v.drift = 0; v.vph = rng.uni(); v.vr = 1 + 0.07f * rng.bi(); v.vd = 1 + 0.3f * rng.bi();
        v.delay = i == 0 ? ht * 0.15f * rng.uni() : ht * rng.uni(); v.lag = 0.002f + ht * 0.8f * rng.uni(); v.dyn = rng.bi(); v.g = 0; v.on = false;
        v.jit = 0; v.vw = rng.bi() * 0.4f; v.sw = rng.bi() * 0.4f; v.drift = rng.bi() * 0.7f; v.scoop = -(0.15f + 0.75f * rng.uni()); v.vt = 0.35f * rng.uni();
    }
    // Eight different vocal tracts: every formant of every lane is placed independently, as in real people.
    for (int l = 0; l < 8; ++l) { const float size = hf * 1.6f * rng.gauss(); laneTilt[l] = 0.55f * rng.gauss(); laneWalk[0][l] = laneWalk[1][l] = 0; for (int f = 0; f < kFormants; ++f) { laneForm[f][l] = size + hf * (f == 0 ? 1.6f : 2.6f) * rng.gauss(); laneGain[f][l] = f == 0 ? 0 : 3.0f * rng.gauss(); } }
    for (auto& q : flux) for (auto& x : q) x = rng.bi() * 0.7f;
    vowRnd = rng.bi(); vowRndT = 0; brRnd = rng.bi();
    bank[0].reset(); bank[1].reset(); bank2 = false; tail2 = 0; for (int l = 0; l < 8; ++l) tilt[l] = chest[l] = 0; for (int l = 0; l < 4; ++l) { nLp[l] = nFl[l] = airLp[l] = airLp2[l] = outF1[l] = outF2[l] = wh1[l] = wh2[l] = 0; nz[l] = rng.next() | 1; }
    airEnv = 0; airRise = 0.045f + 0.05f * rng.uni(); add.reset (rng); gainNow = 0; noiseG = airG = 0; fresh = true;
}

void VocalVoice::startFrom (const VocalVoice& o, const NoteSpec& s, const SectionContext& c) {
    start (s, (float) s.note, 0, c); const float* p = c.p; const float t = p[S::LgTime] * 0.001f, fc = p[S::LgForm];
    softIn = std::max (0.015f, t); soft = 1; env1.kill(); env1.trigger (true); env2 = o.env2;
    burst = 0.5f * p[S::LgBreath]; vibT = o.vibT * p[S::LgVib]; vowT = o.vowT * fc; vowRnd = o.vowRnd; vowRndT = o.vowRndT; brRnd = o.brRnd; brDrift = o.brDrift;
    for (int i = 0; i < 16; ++i) { Singer& v = sing[i]; const Singer& q = o.sing[i]; v.det = q.det; v.vph = q.vph; v.vr = q.vr; v.vd = q.vd; v.vt = q.vt; v.vw = q.vw; v.sw = q.sw; v.dyn = q.dyn; v.drift = q.drift; v.scoop = 0; v.delay = 0.35f * t * rng.uni(); }
    for (int f = 0; f < kFormants; ++f) for (int l = 0; l < 8; ++l) { laneForm[f][l] = lerp (laneForm[f][l], o.laneForm[f][l], fc); laneGain[f][l] = lerp (laneGain[f][l], o.laneGain[f][l], fc); }
    for (int l = 0; l < 8; ++l) { laneTilt[l] = o.laneTilt[l]; for (int w = 0; w < 2; ++w) laneWalk[w][l] = o.laneWalk[w][l]; }
}

void VocalVoice::legatoTo (const NoteSpec& s, float glide, const SectionContext& c) {
    const float* p = c.p; const float to = (float) s.note, interval = std::fabs (to - pitch);
    spec = s; gate = true; sinceOff = 0;
    glFrom = lerp (to, pitch, p[S::LgPitch]); glTo = to; glCurve = p[S::LgCurve];
    glDur = std::max (0.002f, glide > 0 ? glide : p[S::LgTime] * 0.001f * (1 + p[S::LgPorta] * interval / 4)); glT = 0;
    if (env1.releasing()) env1.trigger();
    if (env2.releasing()) env2.trigger();
    vibT *= p[S::LgVib]; burst = std::max (burst, p[S::LgBreath]); vowT *= p[S::LgForm];
    formSlew = lerp (0.006f, std::max (0.02f, p[S::LgTime] * 0.0012f), p[S::LgForm]); formHold = glDur + 0.05f;
}

void VocalVoice::render (const SectionContext& c, float* L, float* R, float* fl, float* fr) {
    const float* p = c.p; const float* g = c.g; const int n = c.n; const float nf = (float) n, sr = c.sr, dt = nf / sr; const Expression& ex = *c.ex;
    if (pending) { stealG -= dt / 0.004f; if (stealG <= 0) { active = true; start (pendSpec, pendFrom, pendGlide, c); } }
    held += dt; vibT += dt; vowT += dt; if (! gate) sinceOff += dt;

    // --- expression -------------------------------------------------------
    const bool mpe = g[G::MpeOn] > 0.5f && spec.ch > 1; const float cs = slewCoef (0.008f, nf, sr);
    const float bendT = ex.bend[1] * g[G::PbRange] + (mpe ? ex.bend[spec.ch] * g[G::MpePb] : 0.0f);
    const float prT = std::max (ex.poly[spec.src & 127], std::max (ex.pressure[1], mpe ? ex.pressure[spec.ch] : 0.0f));
    const float tmT = ((mpe ? ex.timbre[spec.ch] : ex.timbre[1]) - 0.5f) * 2;
    if (fresh) { bendS = bendT; prS = prT; tmS = tmT; } else { bendS += (bendT - bendS) * cs; prS += (prT - prS) * cs; tmS += (tmT - tmS) * cs; }
    auto xp = [&] (int pr, int tm) { return prS * g[pr] + tmS * g[tm]; };

    // --- envelopes ----------------------------------------------------------
    const float e1 = env1.advance (nf, sr, softIn > 0 ? softIn : p[S::A1] * c.ch.attack, p[S::D1], p[S::S1], softOut > 0 ? softOut : p[S::R1]);
    const float e2 = env2.advance (nf, sr, p[S::A2], p[S::D2], p[S::S2], p[S::R2]) * p[S::Amt2] * (p[S::Pol2] > 0.5f ? -1.0f : 1.0f);
    env2Out = e2; const int tgt = (int) p[S::Tgt2]; auto e2to = [&] (int t) { return tgt == t ? e2 : 0.0f; };
    const float slide = glT < 1 ? 0.6f * std::sin (kPi * glT) * std::min (1.0f, std::fabs (glTo - glFrom) * 0.3f) : 0.0f;        // singers ease off while they slide
    const float amp = (e1 * e1 * (3 - 2 * e1) * 0.5f + e1 * 0.5f) * (1 - 0.38f * slide);

    // --- pitch ----------------------------------------------------------------
    if (glT < 1) { glT = std::min (1.0f, glT + dt / glDur); pitch = lerp (glFrom, glTo, std::pow (smoothstep (glT), std::exp2 (glCurve * 2))); } else pitch = glTo;
    const float hum = p[S::HumAmt];
    const float base = pitch + 12 * p[S::Octave] + p[S::Coarse] + 0.01f * (p[S::Fine] + c.mPitchCt) + bendS + 12 * e2to (2) + 2 * xp (G::PrPitch, G::TmPitch);
    const float vibOn = smoothstep ((vibT - p[S::VibDelay]) / 0.7f + (p[S::VibDelay] < 0.01f ? 1.0f : 0.0f));
    const float vibCt = std::max (0.0f, (p[S::VibDepth] * vibOn + 60 * (e2to (4) + ex.wheel * g[G::MwVib] + xp (G::PrVib, G::TmVib))) * c.ch.vibDepth);
    const float vibInc = p[S::VibRate] * c.ch.vibRate * dt;
    const float hz0 = 440 * fexp2 ((base - 69) / 12);

    // --- vowel / formant targets -------------------------------------------
    const auto art = articulation ((int) p[S::Artic], p[S::VowelPos]);
    const float artC = fresh ? 1.0f : slewCoef (p[S::ArtTime] * 0.0004f, nf, sr);
    artPos += (lerp (art.pos, p[S::VowelTgt], p[S::VowelMorph]) - artPos) * artC; nasal += (art.nasal - nasal) * artC;
    if ((vowRndT -= dt) < 0) { vowRndT = 0.7f + rng.uni(); vowRnd = rng.bi(); }
    float vp = artPos + p[S::VowEnvAmt] * fexp2 (-vowT * 3.6067f / p[S::VowEnvTime]) + p[S::VowRand] * vowRnd * 1.6f + c.mVowel + 4 * e2to (1) + 2 * xp (G::PrVowel, G::TmVowel);
    vp = lerp (vp, c.seqVowel, c.seqVowelAmt);
    FormantSet t = vowelProfile (c.section, vp);
    const float shift = (p[S::FmShift] + c.ch.shift + c.mForm + 12 * e2to (0) + 5 * xp (G::PrForm, G::TmForm)) / 12 + flog2 (p[S::FmFreq]);
    const float onset = fexp2 (-held * 20) * (1 - 0.8f * soft);
    const float inten = 1.45f - 0.95f * p[S::FmInt];
    if (formHold > 0 && (formHold -= dt) <= 0) formSlew = 0.012f;
    const float fc = fresh ? 1.0f : slewCoef (formSlew, nf, sr);
    for (int f = 0; f < kFormants; ++f) {
        const int r = S::F1Freq + f * 3;
        t.lf[f] += shift + p[r] / 12; t.db[f] = t.db[f] * inten + p[r + 1] + (f >= 2 ? c.ch.ring * (f == 5 ? 0.3f : 1.0f) - (c.section >= 2 ? 7.0f : 0.0f) : 0);
        if (nasal > 0.001f) { t.db[f] -= nasal * (f == 0 ? 2.0f : 13.0f + (float) f * 2); if (f == 0) t.lf[0] = lerp (t.lf[0], 7.97f, nasal); if (f == 1) t.lf[1] = lerp (t.lf[1], 9.97f, nasal); }
        if (f < 2) t.lf[f] -= (f == 0 ? 0.34f : 0.10f) * hum * onset;               // the jaw opens into the vowel
        t.bw[f] *= p[S::FmWidth] * p[r + 2] * c.ch.width * lerp (1.9f, 0.5f, p[S::FmRes]);
        if (f == 0) t.lf[0] = std::max (t.lf[0], flog2 (hz0 * 1.02f));       // singers raise F1 to follow a high fundamental
        cur.lf[f] += (t.lf[f] - cur.lf[f]) * fc; cur.db[f] += (t.db[f] - cur.db[f]) * fc; cur.bw[f] += (t.bw[f] - cur.bw[f]) * fc;
    }

    // --- levels ------------------------------------------------------------------
    const float bright = c.mSpec + 1.3f * c.seqBright + 0.5f * (std::sqrt (c.seqDyn) - 1) + e2to (5) + xp (G::PrBright, G::TmBright);
    const float vel = lerp (1.0f, spec.vel * std::sqrt (spec.vel), p[S::Vel1]);
    const float gT = vel * clampf (1 + xp (G::PrDyn, G::TmDyn), 0, 2) * stealG * c.seqDyn;
    const int want = std::max (1, c.singers); nSing = want;
    const float detScale = c.ch.detune * (1 + c.mEns) * p[S::HumPitch] * (0.4f + hum) * 0.01f * (want > 1 ? 1.0f : 0.35f);
    const bool needBank = p[S::FmLevel] > 1.0e-4f || fmG > 1.0e-4f || p[S::TxMix] > 1.0e-4f || p[S::BrLevel] > 1.0e-4f;

    // --- singers: excitation into 4 or 8 vocal tracts ---------------------------
    alignas (16) float excA[8 * kMaxChunk], out[4 * kMaxChunk]; float* const exc = excA; float* const exc2 = excA + 4 * kMaxChunk;
    std::memset (exc, 0, sizeof (float) * 4 * (size_t) n); std::memset (exc2, 0, sizeof (float) * 4 * (size_t) n); float maxG = 0, vib0 = 0; bool laneOn[4] = {};
    if (want > 4) { bank2 = true; tail2 = (int) (sr * 0.5f); } else if (bank2 && (tail2 -= n) < 0) { bank2 = false; bank[1].reset(); }
    const float norm = 1 / std::sqrt ((float) want), driftC = std::sqrt (dt) * 1.4f, jc = slewCoef (0.013f, nf, sr), wc = slewCoef (0.22f, nf, sr), wk = std::sqrt (0.22f / dt), jk = std::sqrt (0.013f / dt);
    for (int i = 0; i < 16; ++i) {
        Singer& v = sing[i]; float tg = 0;
        if (i < want && (held > v.delay || v.on)) { v.on = true; tg = amp * norm * (1 + p[S::HumDyn] * hum * 0.7f * v.dyn) * std::max (0.15f, 1 + hum * 0.55f * v.sw); }
        if (tg <= 0 && v.g < 1.0e-5f) { v.g = 0; continue; }
        const float gc = slewCoef (0.0015f + v.lag * hum * (i < want ? 1.0f : 0.5f), nf, sr), g1 = v.g + (tg - v.g) * gc;
        // No human holds a pitch: slow drift, fast jitter, wandering vibrato rate and depth, and a small scoop into the note.
        v.drift += -v.drift * dt * 1.5f + driftC * rng.bi(); v.jit += (rng.bi() * jk - v.jit) * jc; v.vw += (rng.bi() * wk - v.vw) * wc; v.sw += (rng.bi() * wk - v.sw) * wc;
        v.vph += vibInc * v.vr * std::max (0.4f, 1 + 0.30f * hum * v.vw); v.vph -= ffloor (v.vph);
        const float vb = fsin1 (v.vph) * vibCt * v.vd * clampf (1 + 0.8f * hum * v.sw, 0.1f, 2) * smoothstep ((vibT - v.vt * hum * 2) * 3 + (hum < 0.01f ? 1.0f : 0.0f)) * 0.01f; if (i == 0) vib0 = vb;
        const float hp = hum * p[S::HumPitch], hz = 440 * fexp2 ((base + vb + v.det * detScale + hp * (0.045f * v.drift + 0.016f * v.jit) + hum * v.scoop * fexp2 (-held * 14) - 69) / 12);
        maxG = std::max (maxG, g1); laneOn[i & 3] = true;
        if (needBank) {
            const float* tab = GlottalSource::get().tableFor (hz, sr); const auto inc = (uint32_t) (std::min (hz / sr, 0.49f) * 4294967296.0f);
            float* o = (i & 4 ? exc2 : exc) + (i & 3); float a = v.g; const float da = (g1 - v.g) / nf; uint32_t ph = v.ph;
            for (int s = 0; s < n; ++s) { const uint32_t k = ph >> 21; const float f = (float) (int32_t) (ph & 0x1FFFFF) * (1.0f / 2097152.0f); o[s * 4] += (tab[k] + (tab[k + 1] - tab[k]) * f) * a; a += da; ph += inc; }
            v.ph = ph;
        }
        v.g = g1;
    }

    // --- breath and aspiration ----------------------------------------------------
    airEnv += (amp - airEnv) * slewCoef (amp > airEnv ? airRise : 0.09f, nf, sr);      // air is inhaled and exhaled, it never snaps on: a fast noise edge sounds like a hand clap
    burst *= fexp2 (-dt * 10.3f); brDrift += (rng.bi() * 3 - brDrift) * slewCoef (0.35f, nf, sr);
    const float brShape = (1 - 0.7f * p[S::BrEnv]) + 1.8f * p[S::BrEnv] * burst;
    const float brVar = clampf (1 + p[S::BrRand] * (0.7f * brRnd + brDrift) + p[S::BrMod] * std::sin (kTwoPi * (float) std::fmod (c.time * 0.31 + brRnd, 1.0)) + c.mBreath, 0, 3);
    const float brT = c.ch.breath * brVar * brShape * airEnv, nT = std::max (0.0f, p[S::BrLevel] + e2to (3) + xp (G::PrBreath, G::TmBreath) * 0.6f) * brT * 0.7f + c.seqBreath * 0.55f * airEnv, aT = p[S::BrAir] * brT * 0.55f + c.seqBreath * 0.02f * airEnv;
    const float tiltHz = clampf (560 * fexp2 (4.6f * p[S::FmChar] + 1.8f * (spec.vel - 0.6f) + 2.2f * bright + (soft > 0 ? 0.8f : 1.5f) * (e1 - 1) - 0.7f * slide + 1.4f * (ex.expr - 1)) * c.ch.tilt, 150, 20000);
    const float col = p[S::BrColor]; float vl[kMaxChunk] = {}, vr[kMaxChunk] = {}; const float fT = p[S::FmLevel] * (1 - 0.3f * nasal) * (1 - 0.85f * c.seqBreath);        // a breath step turns the voice into air
    auto lpc = [&] (float f) { return 1 - fexp2 (-9.0647203f * std::min (f, sr * 0.45f) / sr); };
    if (nT > 1.0e-5f || noiseG > 1.0e-5f || aT > 1.0e-5f || airG > 1.0e-5f) {
        const F4 cLo (lpc (1400)), cFl (lpc (lerp (p[S::BrFilter], std::min (p[S::BrFilter], 2600.0f), std::min (1.0f, c.seqBreath * 1.5f)))), cAir (lpc (2600)), tx (p[S::BrTex]); const F4 kw (1 - std::fabs (col)), kl (col < 0 ? -col * 3 : 0.0f), kh (col > 0 ? col * 1.2f : 0.0f);
        F4 lo = F4::load (nLp), fl4 = F4::load (nFl), a1 = F4::load (airLp), a2 = F4::load (airLp2), w1 = F4::load (wh1), w2 = F4::load (wh2); float on[4]; for (int l = 0; l < 4; ++l) on[l] = laneOn[l] ? 1.0f : 0.0f; const F4 On = F4::load (on);
        const float dn = (nT - noiseG) / nf, da = (aT - airG) / nf; float a = noiseG, b = airG; float saw[4], sInc[4]; for (int l = 0; l < 4; ++l) { saw[l] = (float) (sing[l].ph >> 8) * (1.0f / 8388608.0f) - 1; sInc[l] = 2 * std::min (hz0 / sr, 0.49f); }
        // When the voiced formants are turned down, breath still speaks through a light whisper tract (F1 + F2 band-pass).
        const float wh = clampf (1 - fT * 1.6f, 0, 1); const F4 cw1 (lpc (std::min (6000.0f, fexp2 (cur.lf[1]) * 1.5f))), cw2 (lpc (fexp2 (cur.lf[0]) * 0.7f)); uint32_t z[4] = { nz[0], nz[1], nz[2], nz[3] };
        for (int s = 0; s < n; ++s) {
            float w[4], t[4]; for (int l = 0; l < 4; ++l) { z[l] ^= z[l] << 13; z[l] ^= z[l] >> 17; z[l] ^= z[l] << 5; w[l] = (float) (int32_t) z[l] * 4.6566129e-10f; }
            for (int l = 0; l < 4; ++l) { saw[l] += sInc[l]; saw[l] -= saw[l] > 1 ? 2.0f : 0.0f; }
            const F4 W = F4::load (w); lo = lo + cLo * (W - lo); const F4 c1 = W * kw + lo * kl + (W - lo) * kh; fl4 = fl4 + cFl * (c1 - fl4);
            const F4 N = fl4 * F4 (a) * (F4 (1) + tx * F4::load (saw)) * On; (F4::load (exc + s * 4) + N).store (exc + s * 4);
            a1 = a1 + cAir * (fl4 - a1); const F4 h = fl4 - a1; a2 = a2 + cAir * (h - a2); ((h - a2) * F4 (b * 0.55f)).store (t); vl[s] += t[0]; vr[s] += t[1];
            if (wh > 0) { w1 = w1 + cw1 * (N - w1); w2 = w2 + cw2 * (w1 - w2); ((w1 - w2) * F4 (wh * 1.1f)).store (t); vl[s] += t[0] + t[2]; vr[s] += t[1] + t[3]; }
            a += dn; b += da;
        }
        lo.store (nLp); fl4.store (nFl); a1.store (airLp); a2.store (airLp2); w1.store (wh1); w2.store (wh2); for (int l = 0; l < 4; ++l) nz[l] = z[l];
        noiseG = nT; airG = aT;
    }

    // --- vocal tract ------------------------------------------------------------------
    const float spT = want == 1 ? 0.0f : want == 2 ? 0.75f : 1.0f; laneSp += (spT - laneSp) * (fresh ? 1.0f : slewCoef (0.03f, nf, sr));
    static const float lanePan[8] = { -0.8f, 0.8f, -0.28f, 0.28f, -0.5f, 0.55f, 0.95f, -0.95f };
    if (needBank) {
        const float solo = want > 1 ? 1.0f : 0.45f, df = (fT - fmG) / nf, fwalk = p[S::HumForm] * hum * solo * 0.16f; const F4 cC (lpc (std::min (hz0 * 1.5f, 1200.0f))), chG (0.30f * (1.2f - p[S::FmInt]));
        for (int B = 0; B < (bank2 ? 2 : 1); ++B) {
            float gl[4], gr[4], ct[4]; float* const x = B ? exc2 : exc;
            for (int l = 0; l < 4; ++l) {
                const int q = B * 4 + l; const float pn = lanePan[q] * laneSp; gl[l] = std::sqrt (0.5f * (1 - pn)); gr[l] = std::sqrt (0.5f * (1 + pn)); ct[l] = lpc (std::min (20000.0f, tiltHz * fexp2 (laneTilt[q] * hum)));
                for (int w = 0; w < 2; ++w) laneWalk[w][q] += (rng.bi() * wk - laneWalk[w][q]) * wc;                                       // articulation is never perfectly still
                for (int f = 0; f < kFormants; ++f) bank[B].setRegion (f, l, fexp2 (cur.lf[f] + (laneForm[f][q] * solo) / 12 + fwalk * laneWalk[f & 1][q]), cur.bw[f], fdb (cur.db[f] + laneGain[f][q] * hum * solo), sr);
            }
            F4 tl = F4::load (tilt + B * 4), cs4 = F4::load (chest + B * 4); const F4 cT = F4::load (ct), Gl = F4::load (gl), Gr = F4::load (gr);
            for (int s = 0; s < n; ++s) { tl = tl + cT * (F4::load (x + s * 4) - tl); tl.store (x + s * 4); }
            bank[B].process (x, out, n); float a = fmG;
            for (int s = 0; s < n; ++s) { cs4 = cs4 + cC * (F4::load (x + s * 4) - cs4); const F4 y = F4::load (out + s * 4) + cs4 * chG; const float yl = (y * Gl).sum(), yr = (y * Gr).sum(); vl[s] += yl * a; vr[s] += yr * a; fl[s] += yl * gT; fr[s] += yr * gT; a += df; }
            tl.store (tilt + B * 4); cs4.store (chest + B * 4);
        }
        fmG = fT;
    }

    // --- additive reinforcement ------------------------------------------------------
    if (p[S::AddLevel] > 1.0e-4f || level > 0) {
        float a[16]; const float hz = hz0 * std::exp2 (vib0 / 12), br = clampf (p[S::AddBright] + bright * 0.5f + c.mHarm * 0.5f, 0, 1.5f);
        const float roll = p[S::AddRoll] + 1.4f - 1.4f * br, mv = p[S::AddMove]; const float lvl = p[S::AddLevel] * amp * 0.42f;
        static const float lh[16] = { 0, 1, 1.5849625f, 2, 2.3219281f, 2.5849625f, 2.8073549f, 3, 3.169925f, 3.3219281f, 3.4594316f, 3.5849625f, 3.7004397f, 3.8073549f, 3.9068906f, 4 };
        float ev[4]; for (int r = 0; r < 4; ++r) ev[r] = fdb (cur.db[r] * 0.6f);
        for (int k = 0; k < 16; ++k) {
            const float h = (float) (k + 1), f = flog2 (hz * h); float e = 0;
            for (int r = 0; r < 4; ++r) { const float d = (f - cur.lf[r]) * 2.4f; e = std::max (e, ev[r] / (1 + d * d)); }    // follow the vowel so both engines fuse
            add.mph[k] += p[S::AddRate] * (0.7f + 0.06f * h) * dt; add.mph[k] -= ffloor (add.mph[k]);
            const float bal = (k & 1) ? 1 - std::max (0.0f, -p[S::AddBal]) : 1 - std::max (0.0f, p[S::AddBal]);
            a[k] = lvl * p[S::H1 + k] * fexp2 (-roll * lh[k]) * (0.25f + 0.75f * e) * (k == 0 ? 1.0f : bal) * (1 + mv * 0.9f * fsin1 (add.mph[k]));
            if (want > 1) {                                                           // a partial sung by many people beats irregularly; a steady one sounds like an organ
                const float rate = clampf (hz * h * 0.004f * (0.4f + hum), 0.5f, 14), rc = slewCoef (0.16f / rate, nf, sr), rk = std::sqrt (0.16f / rate / dt);
                for (auto& q : flux) q[k] += (rng.bi() * rk - q[k]) * rc;
                a[k] *= lerp (1.0f, 1.9f * std::sqrt (flux[0][k] * flux[0][k] + flux[1][k] * flux[1][k]), std::min (1.0f, hum * 2));
            }
        }
        add.process (hz, sr, p[S::AddDet], a, vl, vr, n);
    }

    // --- filter, gain, output ---------------------------------------------------------
    const float ct = flog2 (p[S::FltCut]) + 5 * e2to (7) + 1.2f * c.mSpec; cutS += (ct - cutS) * (fresh ? 1.0f : slewCoef (0.01f, nf, sr));
    const float cut = clampf (fexp2 (cutS), 80, 19000), q = 0.6f + 5 * p[S::FltRes] * p[S::FltRes];
    Svf fL, fR; fL.set (cut, q, sr); fR = fL; fL.ic1 = outF1[0]; fL.ic2 = outF2[0]; fR.ic1 = outF1[1]; fR.ic2 = outF2[1];
    const float dg = (gT - gainNow) / nf; float a = fresh ? gT : gainNow; const float d2 = fresh ? 0.0f : dg; level = 0;
    for (int s = 0; s < n; ++s) { const float l = fL.low (vl[s]) * a, r = fR.low (vr[s]) * a; a += d2; L[s] += l; R[s] += r; level = std::max (level, std::fabs (l) + std::fabs (r)); }
    outF1[0] = fL.ic1; outF2[0] = fL.ic2; outF1[1] = fR.ic1; outF2[1] = fR.ic2;
    gainNow = gT; fresh = false;
    if (! pending && ! env1.active() && maxG < 2.0e-4f && level < 1.0e-4f) { active = false; level = 0; }
}
} // namespace choralis
