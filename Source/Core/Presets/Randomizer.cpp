#include "Patch.h"
#include "../Harmony/ChordRecognition.h"
namespace choralis {
// Musical constraints: tuning stays consonant, levels and resonance stay bounded, ranges / harmony / master / MIDI are never touched.
void randomise (Patch& p, RandomScope scope, int sec, uint32_t seed, const LockSet& locks, float amt) {
    Rng r; r.seed (seed); const auto& T = paramTable(); const uint16_t sc = scaleMask ((int) p.v[G::Scale], &p.v[G::User0]);
    int scale[12], ns = 0; for (int i = 0; i < 12; ++i) if (sc & (1 << i)) scale[ns++] = i;
    const float vowel = r.uni() * 4, attack = r.uni(), bright = r.uni(); const bool sparse = r.uni() < 0.5f;             // shared "mood" keeps the four sections coherent
    int seqLen[4]; for (int& l : seqLen) { static const int o[] = { 8, 16, 12, 16, 6 }; l = o[r.next() % 5]; }
    auto in = [&] (Group g) {
        switch (scope) {
            case RandomScope::Engine: return g == Group::Formant || g == Group::Regions || g == Group::Additive || g == Group::Harmonics || g == Group::Breath || g == Group::Texture || g == Group::Filter;
            case RandomScope::Sequencer: return g == Group::Seq || g == Group::Steps; case RandomScope::Vowel: return g == Group::Vowel; case RandomScope::Animator: return g == Group::Animator || g == Group::Evolution;
            default: return g != Group::Range && g != Group::Master && g != Group::Harmony && g != Group::UserScale && g != Group::Midi && g != Group::Morph && g != Group::Macro && g != Group::Routing; } };
    for (int i = 0; i < kParams; ++i) {
        const auto& q = T[(size_t) i]; const int s = sectionOf (i), id = relativeOf (i); if (locks[(size_t) i]) continue;
        const Group g = q.group; if (! in (g) || (scope == RandomScope::Section && s != sec) || ((scope == RandomScope::Engine || scope == RandomScope::Vowel || scope == RandomScope::Sequencer) && sec >= 0 && s != sec)) continue;
        float lo = 0.12f, hi = 0.85f, set = -1e9f; const float u = r.uni();                      // default: central span of the normalised range
        if (s >= 0) {
            if (id >= S::BaseCount) {
                const int st = (id - S::BaseCount) / StFields, f = (id - S::BaseCount) % StFields; const bool down = st % 4 == 0;
                switch (f) { case StOn: set = down || u < (sparse ? 0.45f : 0.75f); break; case StPitch: set = (float) (scale[r.next() % (uint32_t) ns] + (r.uni() < 0.25f ? 12 : r.uni() < 0.2f ? -12 : 0)); if (down && u < 0.6f) set = 0; break;
                    case StGate: set = 0.35f + 0.6f * u; break; case StVel: set = (down ? 0.75f : 0.5f) + 0.25f * u; break; case StGlide: set = u < 0.12f; break; case StProb: set = u < 0.75f ? 1.0f : 0.6f + r.uni() * 0.35f; break;
                    case StAccent: set = down ? u < 0.6f : u < 0.12f; break; case StTie: set = ! down && u < 0.12f; break; case StVowel: set = u * 4; break; case StBreath: set = u < 0.7f ? 0.0f : r.uni(); break; case StDyn: set = down ? 0.85f + 0.15f * u : 0.4f + 0.6f * u; break; case StBright: set = r.bi() * 0.6f; break; default: set = (float) (st + 1); }
            } else switch (id) {
                case S::Enable: case S::SqRun: case S::SqReset: case S::SqSync: case S::ArSync: case S::ArHold: case S::ArLatch: case S::ArRetrig: continue;
                case S::Volume: set = -9 + 5 * u; break; case S::Pan: set = q.def * (0.3f + 2 * u); break; case S::Octave: case S::Coarse: continue; case S::Fine: set = (u - 0.5f) * 8; break;
                case S::SqOn: if (scope != RandomScope::Sequencer) { continue; } set = 1; break; case S::ArOn: set = u < 0.08f; break; case S::PhOn: set = u < 0.35f; break; case S::ChOn: set = u < 0.5f; break; case S::GlOn: set = u < 0.2f; break; case S::LgOn: set = u < 0.35f; break; case S::LgPortaOn: set = u < 0.2f; break;
                case S::SqLen: set = (float) seqLen[s]; break; case S::SqRate: { static const float o[] = { 6, 8, 4, 6, 7 }; set = o[r.next() % 5]; break; } case S::SqTrans: set = 0; break; case S::SqNotes: set = 1; break; case S::SqBreath: case S::SqDyn: case S::SqBright: lo = 0; hi = 0.6f; break; case S::SqStepLen: lo = 0.6f; hi = 1; break; case S::SqSwing: hi = 0.4f; lo = 0; break;
                case S::ArRate: set = (float) (4 + r.next() % 5); break; case S::VibDepth: lo = 0.05f; hi = 0.5f; break; case S::VibRate: lo = 0.3f; hi = 0.6f; break;
                case S::Artic: set = u < 0.7f ? 0 : (float) (r.next() % 10); break; case S::VowelPos: set = clampf (vowel + r.bi() * 0.7f, 0, 4); break; case S::VowRand: hi = 0.3f; lo = 0; break; case S::VowEnvAmt: set = r.bi() * 1.6f; break;
                case S::FmLevel: lo = 0.6f; hi = 0.95f; break; case S::FmFreq: set = 0.9f + 0.2f * u; break; case S::FmShift: set = r.bi() * 2.5f; break; case S::FmRes: lo = 0.15f; hi = 0.65f; break; case S::FmWidth: lo = 0.3f; hi = 0.65f; break; case S::FmChar: set = clampf (0.25f + 0.5f * bright + 0.1f * r.bi(), 0, 1); break;
                case S::FltRes: lo = 0; hi = 0.4f; break; case S::FltCut: lo = 0.55f; hi = 1; break; case S::AddLevel: lo = 0; hi = 0.5f; break; case S::AddDet: hi = 0.5f; break; case S::BrLevel: case S::BrAir: lo = 0.02f; hi = 0.45f; break;
                case S::TxMix: lo = 0; hi = 0.55f; break; case S::TxPitch: { static const float o[] = { 0, 0, 12, -12, 7, 0 }; set = o[r.next() % 6]; break; } case S::TxFb: lo = 0; hi = 0.65f; break;
                case S::Ensemble: set = (float) (1 + r.next() % 4); break; case S::HumPitch: hi = 0.45f; break; case S::HumTime: hi = 0.6f; break;
                case S::A1: set = 0.01f * std::pow (250.0f, clampf (attack * 0.8f + 0.2f * u, 0, 1)); break; case S::S1: lo = 0.6f; hi = 1; break; case S::R1: lo = 0.45f; hi = 0.8f; break; case S::Amt2: lo = 0; hi = 0.4f; break; case S::Tgt2: { const int q2 = (int) (r.next() % 8); set = q2 == 2 ? 1.0f : (float) q2; break; }
                case S::PhFb: case S::ChFb: lo = 0; hi = 0.6f; break; case S::PhMix: case S::ChMix: hi = 0.6f; break; case S::GlTime: case S::LgTime: hi = 0.7f; break; case S::GlSync: set = 0; break; case S::RevSend: lo = 0.3f; hi = 0.8f; break; case S::DlySend: lo = 0; hi = 0.4f; break; case S::Width: lo = 0.5f; hi = 0.9f; break;
                default: if (g == Group::Regions) { set = q.kind == Kind::Log ? 0.75f + 0.6f * u : r.bi() * (q.unit == "st" ? 1.5f : 5.0f); } }
        } else {
            if (id == G::DlFreeze || id == G::RvFreeze || id == G::DlOn || id == G::RvOn || id == G::AnimOn) continue;
            if (id == G::EvOn) set = u < 0.5f; else if (id == G::EvRand) { lo = 0; hi = 0.4f; } else if (id == G::DlFb) { lo = 0.1f; hi = 0.7f; } else if (id == G::DlSync) set = 1; else if (id == G::DlDivL || id == G::DlDivR) set = (float) (3 + r.next() % 5);
            else if (id == G::RvDecay) set = 2 + 8 * u * u; else if (id == G::RvMix) { lo = 0.35f; hi = 0.8f; } else if (id == G::RvShim) { lo = 0; hi = 0.45f; } else if (id == G::DlMix) { lo = 0.2f; hi = 0.6f; } else if (id == G::RvLow) { lo = 0.3f; hi = 0.65f; } else if (id == G::DlHp) { lo = 0.2f; hi = 0.6f; }
            else if (g == Group::Animator) { const int f = (id - G::AnVowelRate) % 6; if (f == 0) { lo = 0.2f; hi = 0.55f; } else if (f == 5) { lo = 0; hi = 0.6f; } else if (f == 4) set = u < 0.75f ? 0 : (float) (1 + r.next() % 6); }
        }
        const float cur = p.v[(size_t) i]; float t = set > -1e8f ? q.clamp (set) : q.toPlain (lo + (hi - lo) * u);
        if (q.steps() == 0 && amt < 1) t = q.toPlain (lerp (q.toNorm (cur), q.toNorm (t), amt)); else if (q.steps() > 0 && r.uni() > amt) t = cur;
        p.v[(size_t) i] = t;
    }
}
}
