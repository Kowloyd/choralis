#include "ParamTable.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

namespace choralis {

float ParamInfo::toPlain (float n) const {
    n = std::clamp (n, 0.0f, 1.0f);
    switch (kind) {
        case Kind::Lin: return min + n * (max - min);
        case Kind::Log: return min * std::pow (max / min, n);
        default:        return std::round (min + n * (max - min));
    }
}
float ParamInfo::toNorm (float p) const {
    p = clamp (p);
    if (kind == Kind::Log) return std::log (p / min) / std::log (max / min);
    return (p - min) / (max - min);
}
float ParamInfo::clamp (float p) const {
    if (! std::isfinite (p)) return def;
    p = std::clamp (p, min, max);
    return steps() > 0 ? std::round (p) : p;
}

std::string noteName (int m) {
    static const char* n[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    return std::string (n[((m % 12) + 12) % 12]) + std::to_string (m / 12 - 1);
}

std::string ParamInfo::text (float p) const {
    char b[48];
    if (kind == Kind::Bool) return p > 0.5f ? "On" : "Off";
    if (kind == Kind::Choice) return choices[(size_t) std::clamp ((int) std::lround (p), 0, (int) choices.size() - 1)];
    if (unit == "note") return noteName ((int) std::lround (p));
    if (unit == "vowel") {
        static const char* v = "AEIOU";
        const int i = std::clamp ((int) p, 0, 4); const int pc = (int) std::lround ((p - (float) i) * 100);
        if (pc == 0 || i == 4) std::snprintf (b, sizeof b, "%c", v[i]);
        else std::snprintf (b, sizeof b, "%c>%c %d%%", v[i], v[i + 1], pc);
        return b;
    }
    if (unit.empty() && kind == Kind::Lin && max <= 1.5f) { std::snprintf (b, sizeof b, "%d %%", (int) std::lround (p * 100)); return b; }
    const int dec = kind == Kind::Int ? 0 : std::abs (p) >= 100 ? 0 : std::abs (p) >= 10 ? 1 : 2;
    std::snprintf (b, sizeof b, "%.*f %s", dec, (double) p, unit.c_str());
    return b;
}

const char* sectionName (int s) { static const char* n[] = { "Soprano", "Alto", "Tenor", "Baritone" }; return n[s & 3]; }
const char* groupName (Group g) {
    static const char* n[] = { "Mix","Voice","Range","Filter","Vowel","Formant","Formant Regions","Additive","Harmonics","Breath & Noise",
        "Texture","Human Voice","Envelope 1","Envelope 2","Glide","Legato","Phaser","Chorus","Arpeggiator","Sequencer","Steps","Master",
        "Harmony","User Scale","Animator","Evolution","Routing","Delay","LUSH BIG","Macros","MIDI / MPE","Morph" };
    return n[(int) g];
}

static ParamInfo make (const char* id, const char* name, float mn, float mx, float df, Kind k, const char* u, Group g) {
    ParamInfo p; p.id = id; p.name = name; p.min = mn; p.max = mx; p.def = df; p.kind = k; p.group = g;
    if (k == Kind::Choice) { std::string s = u, t; for (char c : s + ",") if (c == ',') { p.choices.push_back (t); t.clear(); } else t += c; }
    else p.unit = u;
    return p;
}

const std::vector<ParamInfo>& paramTable() {
    static const std::vector<ParamInfo> table = [] {
        std::vector<ParamInfo> t; t.reserve ((size_t) kParams);
#define P(e,id,nm,mn,mx,df,k,u,g) t.push_back (make (id, nm, (float) (mn), (float) (mx), (float) (df), Kind::k, u, Group::g));
#include "GlobalParams.def"
#undef P
        std::vector<ParamInfo> sec;
#define P(e,id,nm,mn,mx,df,k,u,g) sec.push_back (make (id, nm, (float) (mn), (float) (mx), (float) (df), Kind::k, u, Group::g));
#include "SectionParams.def"
#undef P
        for (int s = 0; s < kSteps; ++s) {
            const std::string n = std::to_string (s + 1);
            auto add = [&] (const char* id, const char* nm, float mn, float mx, float df, Kind k, const char* u) {
                auto p = make (id, nm, mn, mx, df, k, u, Group::Steps);
                p.id = "st" + n + "_" + p.id; p.name = "Step " + n + " " + p.name; p.automatable = false; sec.push_back (p);
            };
            add ("on", "On", 0, 1, 1, Kind::Bool, "");            add ("pitch", "Pitch", -24, 24, 0, Kind::Int, "st");
            add ("gate", "Gate", 0.05f, 1, 0.8f, Kind::Lin, "");  add ("vel", "Velocity", 0, 1, 0.8f, Kind::Lin, "");
            add ("glide", "Glide", 0, 1, 0, Kind::Bool, "");      add ("prob", "Probability", 0, 1, 1, Kind::Lin, "");
            add ("acc", "Accent", 0, 1, 0, Kind::Bool, "");       add ("tie", "Tie", 0, 1, 0, Kind::Bool, "");
            add ("vowel", "Vowel", 0, 4, (float) (s % 5), Kind::Lin, "vowel"); add ("order", "Order", 1, 16, (float) (s + 1), Kind::Int, "");
            add ("breath", "Breath", 0, 1, 0, Kind::Lin, "");     add ("dyn", "Dynamics", 0, 1, 1, Kind::Lin, "");  add ("bright", "Brightness", -1, 1, 0, Kind::Lin, "");
        }
        static const char* pre[] = { "sop_", "alt_", "ten_", "bar_" };
        static const float lo[] = { 60, 55, 48, 36 }, hi[] = { 84, 76, 69, 64 }, pan[] = { -0.3f, 0.3f, -0.15f, 0.15f };
        for (int s = 0; s < kSections; ++s)
            for (size_t i = 0; i < sec.size(); ++i) {
                auto p = sec[i]; p.id = pre[s] + p.id; p.name = std::string (sectionName (s)) + " " + p.name;
                if (i == S::RangeLo) p.def = lo[s];
                if (i == S::RangeHi) p.def = hi[s];
                if (i == S::Pan) p.def = pan[s];
                t.push_back (p);
            }
        return t;
    }();
    return table;
}

int findParam (const std::string& id) {
    static const std::unordered_map<std::string, int> m = [] {
        std::unordered_map<std::string, int> r; const auto& t = paramTable();
        for (size_t i = 0; i < t.size(); ++i) r[t[i].id] = (int) i;
        return r; }();
    auto it = m.find (id); return it == m.end() ? -1 : it->second;
}

ParamArray defaultParams() {
    ParamArray a{}; const auto& t = paramTable();
    for (size_t i = 0; i < a.size(); ++i) a[i] = t[i].def;
    return a;
}
} // namespace choralis
