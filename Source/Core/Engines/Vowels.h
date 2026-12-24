// VowelEngine data: published vocal formant measurements (frequency Hz, level dB, bandwidth Hz)
// for A E I O U in four voice types, plus the articulation and character models.
#pragma once
#include "../DSP/Common.h"
namespace choralis {
constexpr int kFormants = 6;
struct FormantSet { float lf[kFormants], db[kFormants], bw[kFormants]; };   // lf = log2(Hz)

inline FormantSet vowelProfile (int section, float pos) {
    struct V { float f[5], a[5], b[5]; };
    static const V T[4][5] = {
     {{{800,1150,2900,3900,4950},{0,-6,-32,-20,-50},{80,90,120,130,140}},{{350,2000,2800,3600,4950},{0,-20,-15,-40,-56},{60,100,120,150,200}},
      {{270,2140,2950,3900,4950},{0,-12,-26,-26,-44},{60,90,100,120,120}},{{450,800,2830,3800,4950},{0,-11,-22,-22,-50},{70,80,100,130,135}},
      {{325,700,2700,3800,4950},{0,-16,-35,-40,-60},{50,60,170,180,200}}},
     {{{800,1150,2800,3500,4950},{0,-4,-20,-36,-60},{80,90,120,130,140}},{{400,1600,2700,3300,4950},{0,-24,-30,-35,-60},{60,80,120,150,200}},
      {{350,1700,2700,3700,4950},{0,-20,-30,-36,-60},{50,100,120,150,200}},{{450,800,2830,3500,4950},{0,-9,-16,-28,-55},{70,80,100,130,135}},
      {{325,700,2530,3500,4950},{0,-12,-30,-40,-64},{50,60,170,180,200}}},
     {{{650,1080,2650,2900,3250},{0,-6,-7,-8,-22},{80,90,120,130,140}},{{400,1700,2600,3200,3580},{0,-14,-12,-14,-20},{70,80,100,120,120}},
      {{290,1870,2800,3250,3540},{0,-15,-18,-20,-30},{40,90,100,120,120}},{{400,800,2600,2800,3000},{0,-10,-12,-12,-26},{40,80,100,120,120}},
      {{350,600,2700,2900,3300},{0,-20,-17,-14,-26},{40,60,100,120,120}}},
     {{{600,1040,2250,2450,2750},{0,-7,-9,-9,-20},{60,70,110,120,130}},{{400,1620,2400,2800,3100},{0,-12,-9,-12,-18},{40,80,100,120,120}},
      {{250,1750,2600,3050,3340},{0,-30,-16,-22,-28},{60,90,100,120,120}},{{400,750,2400,2600,2900},{0,-11,-21,-20,-40},{40,80,100,120,120}},
      {{350,600,2400,2675,2950},{0,-20,-32,-28,-36},{40,60,100,120,120}}}};
    static const auto LF = [] { struct { float v[4][5][5]; } r; for (int s = 0; s < 4; ++s) for (int v = 0; v < 5; ++v) for (int f = 0; f < 5; ++f) r.v[s][v][f] = std::log2 (T[s][v].f[f]); return r; }();
    pos = clampf (pos, 0, 4);
    const int i = std::min (3, (int) pos); const float t = pos - (float) i;
    const V& a = T[section & 3][i]; const V& b = T[section & 3][i + 1];
    FormantSet r;
    for (int k = 0; k < 5; ++k) {
        r.lf[k] = lerp (LF.v[section & 3][i][k], LF.v[section & 3][i + 1][k], t);
        r.db[k] = std::max (-46.0f, lerp (a.a[k], b.a[k], t));
        r.bw[k] = lerp (a.b[k], b.b[k], t);
    }
    r.lf[5] = r.lf[4] + 0.3f; r.db[5] = r.db[4] - 5; r.bw[5] = r.bw[4] * 1.4f;   // sixth region: air above the singer's formant
    return r;
}

// Articulation -> vowel position + nasal closure (0 open .. 1 closed lips)
struct Articulation { float pos, nasal; };
inline Articulation articulation (int i, float freePos) {
    switch (i) {
        case 1: return { 0.0f, 0 };    case 2: return { 3.0f, 0 };     case 3: return { 4.0f, 0 };
        case 4: return { 0.9f, 0 };    case 5: return { 1.75f, 0 };    case 6: return { 3.7f, 0.75f };
        case 7: return { 3.95f, 1.0f };case 8: return { 3.6f, 0.12f }; case 9: return { 0.3f, 0 };
        default: return { freePos, 0 };
    }
}

struct CharacterProfile { float tilt, vibDepth, vibRate, breath, width, ring, shift, attack, detune, drive; };
inline CharacterProfile characterProfile (int i) {
    static const CharacterProfile t[] = {
      //  tilt  vibD  vibR  brth  width ring shift atk  det   drive
        { 0.75f,0.35f,0.95f,0.60f,0.90f, 0, 0.3f,1.0f,0.55f,0.00f },   // Pure
        { 1.00f,1.00f,1.00f,1.00f,1.00f, 0, 0.0f,1.0f,1.00f,0.05f },   // Natural
        { 1.45f,1.35f,1.06f,0.85f,0.90f, 4,-0.4f,0.8f,1.10f,0.18f },   // Dramatic
        { 1.60f,2.10f,1.10f,0.45f,0.80f,10,-0.6f,1.1f,1.05f,0.12f },   // Operatic
        { 0.60f,0.60f,0.85f,2.10f,1.35f,-3, 0.8f,1.6f,1.30f,0.00f },   // Ethereal
        { 0.42f,0.80f,0.88f,1.00f,0.95f,-6,-2.2f,1.2f,1.10f,0.10f },   // Dark
        { 2.60f,0.90f,1.12f,0.90f,0.75f, 7, 0.5f,0.4f,1.25f,0.55f } }; // Aggressive
    return t[std::clamp (i, 0, 6)];
}
} // namespace choralis
