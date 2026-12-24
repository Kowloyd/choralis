#include "Modulators.h"
namespace choralis {
const char* modSourceName (int i) { static const char* n[] = { "-", "EPIC", "DARK", "AIR", "SIZE", "MOTION", "HUMAN", "SPACE", "INTENSITY", "Mod Wheel", "Pressure", "Expression", "Timbre", "Aftertouch" }; return n[std::clamp (i, 0, kModSources - 1)]; }
ModSlots defaultMacroMap() {
    ModSlots m{}; int n = 0; auto add = [&] (int s, int t, float d) { m[(size_t) n++] = { s, t, d }; };
    auto all = [&] (int s, int id, float d) { for (int k = 0; k < 4; ++k) add (s, secParam (k, id), d); };
    add (1, G::RvSize, 0.3f); add (1, G::RvShim, 0.3f); add (1, secParam (0, S::Volume), 0.05f); add (1, secParam (3, S::AddLevel), 0.4f); add (1, secParam (3, S::Volume), 0.06f);
    all (2, S::FltCut, -0.45f); add (2, G::RvDamp, 0.4f);
    all (3, S::BrAir, 0.45f);
    add (4, G::RvDecay, 0.35f); all (4, S::Width, 0.3f);
    add (5, G::AnVowelAmt, 0.5f); add (5, G::AnSpecAmt, 0.5f); add (5, G::AnStereoAmt, 0.5f);
    add (6, secParam (0, S::HumPitch), 0.35f); add (6, secParam (1, S::HumPitch), 0.4f); add (6, secParam (2, S::HumPitch), 0.4f); add (6, secParam (3, S::HumPitch), 0.3f);
    add (7, G::RvMix, 0.35f); add (7, G::DlMix, 0.4f);
    all (8, S::FmChar, 0.35f);
    return m;
}
void ModulationMatrix::apply (const ModSlots& s, const float* src, const float* base, float* eff) {
    const auto& t = paramTable(); bool done[kModSlots] = {};
    for (int i = 0; i < kModSlots; ++i) {
        const auto& a = s[(size_t) i]; if (done[i] || a.source <= 0 || a.source >= kModSources || a.target < 0 || a.target >= kParams) continue;
        const auto& info = t[(size_t) a.target]; if (info.group == Group::Macro || info.group == Group::Morph) continue;           // no feedback loops
        float add = 0; for (int j = i; j < kModSlots; ++j) if (s[(size_t) j].target == a.target && s[(size_t) j].source > 0 && s[(size_t) j].source < kModSources) { add += src[s[(size_t) j].source] * s[(size_t) j].depth; done[j] = true; }
        if (add != 0) eff[a.target] = info.toPlain (info.toNorm (base[a.target]) + add);
    }
}
}
