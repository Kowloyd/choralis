#include "Patch.h"
#include <locale>
#include <sstream>
namespace choralis {
static bool isSeq (Group g) { return g == Group::Seq || g == Group::Steps; }
std::string writePatch (const Patch& p, PatchScope sc, int sec) {
    std::ostringstream o; o.imbue (std::locale::classic()); o.precision (9); const auto& t = paramTable();
    static const char* kind[] = { "full", "section", "sequencer" }; o << "CHORALIS " << kStateVersion << ' ' << kind[(int) sc] << "\nname=" << p.name << "\ncategory=" << p.category << '\n';
    for (int i = 0; i < kParams; ++i) {
        const auto& q = t[(size_t) i];
        if (sc == PatchScope::Full) o << q.id << '=' << p.v[(size_t) i] << '\n';
        else if (sectionOf (i) == sec && (sc == PatchScope::Section || isSeq (q.group))) o << '*' << q.id.substr (4) << '=' << p.v[(size_t) i] << '\n';       // '*' = section-relative
    }
    if (sc == PatchScope::Full) for (auto& s : p.mod) if (s.source > 0 && s.target >= 0) o << "mod=" << s.source << ' ' << t[(size_t) s.target].id << ' ' << s.depth << '\n';
    return o.str();
}
bool readPatch (const std::string& text, Patch& p, int sec) {
    std::istringstream in (text); std::string l; if (! std::getline (in, l) || l.rfind ("CHORALIS ", 0) != 0) return false;
    const bool full = l.find ("full") != std::string::npos; if (full) p.mod = {}; size_t ms = 0; static const char* pre[] = { "sop_", "alt_", "ten_", "bar_" }; const auto& t = paramTable();
    while (std::getline (in, l)) {
        if (! l.empty() && l.back() == '\r') l.pop_back(); const auto e = l.find ('='); if (e == std::string::npos) continue; std::string k = l.substr (0, e); const std::string v = l.substr (e + 1);
        if (k == "name") { if (full) p.name = v; continue; } if (k == "category") { if (full) p.category = v; continue; }
        std::istringstream s (v); s.imbue (std::locale::classic());
        if (k == "mod") { ModSlot m; std::string id; if (s >> m.source >> id >> m.depth && ms < p.mod.size()) { m.target = findParam (id); m.depth = clampf (m.depth, -1, 1); if (m.target >= 0 && m.source > 0 && m.source < kModSources) p.mod[ms++] = m; } continue; }
        if (! k.empty() && k[0] == '*') k = pre[sec & 3] + k.substr (1);
        float f; const int i = findParam (k); if (i >= 0 && (s >> f)) p.v[(size_t) i] = t[(size_t) i].clamp (f);
    }
    return true;
}
Patch morph (const Patch& a, const Patch& b, const Patch& c, const Patch& d, float x, float y) {
    x = clampf (x, 0, 1); y = clampf (y, 0, 1); const Patch* q[4] = { &a, &b, &c, &d }; const float w[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y }; const auto& t = paramTable();
    int top = 0; for (int i = 1; i < 4; ++i) if (w[i] > w[top]) top = i;
    Patch r = *q[top];                                                             // switches, choices and routing follow the dominant corner
    for (size_t i = 0; i < (size_t) kParams; ++i) {
        const auto& p = t[i]; if (p.group == Group::Morph) continue; if (p.kind == Kind::Choice || p.kind == Kind::Bool) continue;
        float s = 0; for (int k = 0; k < 4; ++k) s += w[k] * p.toNorm (q[k]->v[i]); r.v[i] = p.toPlain (s);        // normalised domain: log parameters glide geometrically
    }
    r.name = "Morph"; r.category = "User"; return r;
}
}
