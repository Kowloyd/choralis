// ChoirAnimator, ChoirEvolutionEngine and the ModulationMatrix behind the Macros.
#pragma once
#include "../DSP/Common.h"
#include "../Params/ParamTable.h"
namespace choralis {
struct Motion { float vowel = 0, pitchCt = 0, form = 0, breath = 0, ens = 0, spec = 0, harm = 0, tex = 0, pan = 0, gain = 1; };

class ChoirAnimator { // eight independent lanes; every section reads them at a different phase so the choir breathes, not wobbles
public:
    void reset() { for (auto& p : ph) p = 0; }
    void advance (const float* g, double dtSec, double beats, bool locked) {
        static const double len[] = { 0, 64, 32, 16, 8, 4, 2, 1, 0.5 };
        for (int l = 0; l < 8; ++l) { const float* a = g + G::AnVowelRate + l * 6; const int sy = (int) a[4]; if (sy > 0) { free[l] = false; pos[l] = beats / len[sy]; (void) locked; } else { ph[l] += a[0] * dtSec; pos[l] = ph[l]; free[l] = true; } }
    }
    void apply (const float* g, int section, Motion& m) const {
        if (g[G::AnimOn] < 0.5f) return;
        auto v = [&] (int l) { const float* a = g + G::AnVowelRate + l * 6; return lfoShape ((int) a[2], pos[l] + a[3] / 360 + section * 0.23, (uint32_t) (l * 31 + section * 7 + 3)) * a[1] * a[5]; };
        m.vowel += 2.4f * v (0); m.pitchCt += 45 * v (1); m.form += 5 * v (2); m.breath += 1.6f * v (3); m.ens += 1.5f * v (4);
        m.gain *= dbToGain (12 * v (5) - 12 * g[G::AnSwellDepth] * g[G::AnSwellAmt]); m.pan += v (6); m.spec += 1.3f * v (7);
    }
private:
    double ph[8] = {}, pos[8] = {}; bool free[8] = {};
};

class ChoirEvolutionEngine { // slow multi-stage transformation; a pure function of elapsed time unless Randomness is raised
public:
    void restart (uint32_t s) { t = 0; seed = s; }
    void advance (const float* g, double dt) { t += dt * g[G::EvSpeed]; }
    void apply (const float* g, int section, Motion& m) const {
        if (g[G::EvOn] < 0.5f) return;
        const float r = g[G::EvRand], d = g[G::EvDepth];
        auto lane = [&] (int l) {
            const double x = t * (1 + 0.21 * l) + (l == 4 ? 0 : section * 0.11); float u = 0.5f - 0.5f * std::cos (kTwoPi * (float) (x - std::floor (x)));  // starts at 0: the patch opens as designed
            u = std::pow (u, std::exp2 (-1.6f * g[G::EvCurve])); return d * lerp (u, u * (0.5f + 0.5f * lfoShape (4, x * 2.3, seed + (uint32_t) (l * 13 + section))) * 1.6f, r); };
        m.spec += 1.6f * g[G::EvSpec] * lane (0); m.vowel += 3.2f * g[G::EvVowel] * lane (1); m.harm += 1.8f * g[G::EvHarm] * lane (2);
        m.tex += 0.7f * g[G::EvTex] * lane (3); m.gain *= 1 - 0.75f * g[G::EvDyn] * lane (4);
    }
private:
    double t = 0; uint32_t seed = 1;
};

// Sources: 0 none, 1-8 macros, 9 mod wheel, 10 channel pressure, 11 expression, 12 timbre (CC74), 13 aftertouch max
struct ModSlot { int source = 0, target = -1; float depth = 0; bool operator== (const ModSlot&) const = default; };   // depth: signed, in normalised parameter range (polarity = sign)
using ModSlots = std::array<ModSlot, kModSlots>;
constexpr int kModSources = 14;
const char* modSourceName (int);
ModSlots defaultMacroMap();
class ModulationMatrix {
public:
    // eff = base + sum(source * depth) computed in the normalised domain, then converted back to plain units
    static void apply (const ModSlots&, const float* sources, const float* base, float* eff);
};
}
