// 200 factory presets. Each line is a hand-written recipe in terms of real parameter ids:
//   id=value         section parameter on all four sections, or a global parameter
//   sop_id=value     one section only
//   #base            starts from an archetype   seq=/on=/vows=  step pitch, rhythm and vowel lists
#include "Patch.h"
#include <cstdlib>
#include <map>
#include <sstream>
namespace choralis {
static const std::map<std::string, const char*> kBase = {
 {"epic","char=2 ens=3 vowel=.2 fmchar=.58 env1a=.12 env1r=1.1 vibdepth=26 fmint=.7 revsend=.55 width=1.2 rvmode=0 rvdecay=4.5 rvsize=1.1 addlevel=.08 bar_addlevel=.18 humtime=34 voicing=3"},
 {"dark","char=5 ens=3 vowel=3.4 fmchar=.3 env1a=.5 env1r=2 fltcut=4200 fmshift=-1.5 vibdepth=14 revsend=.6 rvmode=1 rvdecay=6 rvdamp=.65 rvshim=0 bar_vol=-4 sop_vol=-10 addlevel=.1 addroll=1.9"},
 {"eth","char=4 ens=3 vowel=2.8 fmchar=.42 env1a=1.1 env1r=3 brlevel=.26 brair=.14 txmix=.16 revsend=.75 rvmode=0 rvdecay=7 rvshim=.12 rvdamp=.35 width=1.35 vibdepth=12 an_vowel_amt=.35 an_stereo_amt=.35"},
 {"real","char=1 ens=3 env1a=.12 env1r=.55 vibdepth=24 ens=4 lgon=1 lgtime=190 brlevel=.12 txmix=0 revsend=.75 rvdecay=3.2 rvsize=.85 rvshim=0 addlevel=0 human=.75 humpitch=13 humtime=34 humform=.55"},
 {"amb","char=4 ens=2 vowel=3 env1a=2 env1r=5 txmix=.55 txsize=420 txdens=16 txfb=.45 revsend=.8 rvmode=1 rvdecay=10 rvshim=.14 dlysend=.35 width=1.4 an_vowel_amt=.5 an_spec_amt=.4 an_swell_amt=.25 evon=1"},
 {"exp","char=1 ens=2 txmix=.45 revsend=.4 dlysend=.3 an_form_amt=.5"},
 {"fem","ten_on=0 bar_on=0 sop_rangelo=57 sop_rangehi=88 alt_rangelo=48 alt_rangehi=74 sop_pan=-.4 alt_pan=.4"},
 {"male","sop_on=0 alt_on=0 ten_rangelo=48 ten_rangehi=76 bar_rangelo=33 bar_rangehi=60 ten_pan=-.35 bar_pan=.35"}};
struct Recipe { const char* name; int cat; const char* r; };
static const char* kCats[] = { "Epic Cinematic", "Dark Choir", "Ethereal Choir", "Female Choir", "Male Choir", "Mixed Choir", "Ambient Vocal Pads", "Experimental Voices" };
static const Recipe kR[] = {
#include "FactoryRecipes.inc"
};
static const float kTrim[] = {
#include "FactoryTrims.inc"
};
static void setId (Patch& p, const std::string& id, float v) {
    static const char* pre[] = { "sop_", "alt_", "ten_", "bar_" }; const auto& T = paramTable(); int i = findParam (id);
    if (i >= 0) { p.v[(size_t) i] = T[(size_t) i].clamp (v); return; }
    for (auto* s : pre) if ((i = findParam (s + id)) >= 0) p.v[(size_t) i] = T[(size_t) i].clamp (v);
}
bool factoryIdValid (const std::string& id) { return findParam (id) >= 0 || findParam ("sop_" + id) >= 0; }
static void apply (Patch& p, const std::string& r) {
    std::istringstream in (r); std::string w;
    while (in >> w) {
        if (w[0] == '#') { apply (p, kBase.at (w.substr (1))); continue; }
        const auto e = w.find ('='); std::string k = w.substr (0, e), v = w.substr (e + 1); int s0 = 0, s1 = 3;
        static const std::map<std::string, int> sx = { {"sop_",0},{"alt_",1},{"ten_",2},{"bar_",3} }; if (k.size() > 4 && sx.count (k.substr (0, 4)) && (k.substr (4) == "seq" || k.substr (4) == "hits" || k.substr (4) == "vows")) { s0 = s1 = sx.at (k.substr (0, 4)); k = k.substr (4); }
        if (k == "seq" || k == "vows") {
            std::istringstream l (v); std::string t; std::vector<float> x; while (std::getline (l, t, ',')) x.push_back ((float) std::atof (t.c_str()));
            for (int s = s0; s <= s1; ++s) { if (k == "seq") { p.v[(size_t) secParam (s, S::SqOn)] = 1; p.v[(size_t) secParam (s, S::SqLen)] = (float) x.size(); } else p.v[(size_t) secParam (s, S::VowSeq)] = 1; for (int j = 0; j < kSteps; ++j) p.v[(size_t) secParam (s, stepId (j, k == "seq" ? StPitch : StVowel))] = x[(size_t) j % x.size()]; }
        } else if (k == "hits") { // x = hit, X = accent, - = rest, _ = tie, / = glide
            for (int s = s0; s <= s1; ++s) { p.v[(size_t) secParam (s, S::SqOn)] = 1; for (int j = 0; j < kSteps; ++j) { const char c = v[(size_t) j % v.size()]; auto set = [&] (int f, float q) { p.v[(size_t) secParam (s, stepId (j, f))] = q; }; set (StOn, c != '-'); set (StAccent, c == 'X'); set (StTie, c == '_'); set (StGlide, c == '/'); } }
        } else setId (p, k, (float) std::atof (v.c_str()));
    }
}
int factoryCount() { return (int) std::size (kR); }
PresetInfo factoryInfo (int i) { const auto& r = kR[(size_t) std::clamp (i, 0, factoryCount() - 1)]; return { r.name, kCats[r.cat] }; }
const char* factoryRecipe (int i) { return kR[(size_t) i].r; }
const std::vector<std::string>& factoryCategories() { static const std::vector<std::string> c (std::begin (kCats), std::end (kCats)); return c; }
Patch factoryPatch (int i) {
    i = std::clamp (i, 0, factoryCount() - 1); Patch p; p.name = kR[i].name; p.category = kCats[kR[i].cat]; Rng r; r.seed ((uint32_t) i * 193u + 17u); apply (p, kR[i].r);
    // Voicing detail so the four sections are never clones: small, seeded offsets around the written recipe.
    const auto& T = paramTable(); auto nudge = [&] (int idx, float amt) { auto& v = p.v[(size_t) idx]; const auto& q = T[(size_t) idx]; v = q.toPlain (q.toNorm (v) + amt * r.bi()); };
    for (int s = 0; s < 4; ++s) { for (int id : { S::VibRate, S::HumPitch, S::HumTime, S::A1, S::R1, S::BrFilter, S::AddRate, S::TxSize, S::TxDens, S::PhRate, S::ChRate }) nudge (secParam (s, id), 0.035f); for (int f = 0; f < 6; ++f) nudge (secParam (s, S::F1Freq + f * 3), 0.03f); }
    for (int l = 0; l < 8; ++l) nudge (G::AnVowelRate + l * 6, 0.06f);
    if (i < (int) std::size (kTrim)) p.v[G::MasterVol] = T[G::MasterVol].clamp (p.v[G::MasterVol] + kTrim[i]);
    return p;
}
}
