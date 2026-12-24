#include "ChordRecognition.h"
#include <bit>
namespace choralis {
static constexpr uint16_t m (std::initializer_list<int> l) { uint16_t r = 0; for (int i : l) r = (uint16_t) (r | (1 << (i % 12))); return r; }
static const ChordType kTypes[] = {
    { "", m ({0,4,7}), "Major" },            { "m", m ({0,3,7}), "Minor" },           { "dim", m ({0,3,6}), "Diminished" },    { "aug", m ({0,4,8}), "Augmented" },
    { "sus2", m ({0,2,7}), "Suspended" },    { "sus4", m ({0,5,7}), "Suspended" },    { "7", m ({0,4,7,10}), "Dominant 7th" }, { "maj7", m ({0,4,7,11}), "Major 7th" },
    { "m7", m ({0,3,7,10}), "Minor 7th" },   { "m(maj7)", m ({0,3,7,11}), "Minor-major 7th" }, { "dim7", m ({0,3,6,9}), "Diminished 7th" }, { "m7b5", m ({0,3,6,10}), "Half-diminished" },
    { "7sus4", m ({0,5,7,10}), "Suspended" },{ "6", m ({0,4,7,9}), "Sixth" },         { "m6", m ({0,3,7,9}), "Minor sixth" },  { "add9", m ({0,2,4,7}), "Added 9th" },
    { "m(add9)", m ({0,2,3,7}), "Added 9th" },{ "9", m ({0,2,4,7,10}), "Ninth" },     { "maj9", m ({0,2,4,7,11}), "Ninth" },   { "m9", m ({0,2,3,7,10}), "Ninth" },
    { "11", m ({0,2,4,5,7,10}), "Eleventh" },{ "m11", m ({0,2,3,5,7,10}), "Eleventh" },{ "maj7#11", m ({0,2,4,6,7,11}), "Eleventh" },
    { "13", m ({0,2,4,7,9,10}), "Thirteenth" },{ "maj13", m ({0,2,4,7,9,11}), "Thirteenth" },{ "m13", m ({0,2,3,7,9,10}), "Thirteenth" },
    { "13", m ({0,2,4,5,7,9,10}), "Thirteenth" }, { "5", m ({0,7}), "Power" } };
const ChordType* chordTypes (int& c) { c = (int) std::size (kTypes); return kTypes; }

ChordInfo recogniseChord (uint16_t pcs, int bass) {
    ChordInfo best; best.bass = bass; if (std::popcount (pcs) < 2) return best;
    int bs = -1000;
    for (int root = 0; root < 12; ++root) {
        if (! (pcs & (1 << root))) continue;                                       // rootless voicings are ambiguous: require the root
        const uint16_t rel = rotatePcs (pcs, -root);
        for (int t = 0; t < (int) std::size (kTypes); ++t) {
            const uint16_t ty = kTypes[t].mask; const int extra = std::popcount ((uint16_t) (rel & ~ty)), miss = std::popcount ((uint16_t) (ty & ~rel));
            const bool fifthOnly = (ty & ~rel) == (1 << 7);                        // an omitted perfect fifth is normal voicing practice
            int s = 100 - 30 * extra - (fifthOnly ? 8 : 25 * miss) + (root == bass ? 12 : 0) - t / 4;
            if (s > bs) { bs = s; best.root = root; best.type = t; best.mask = rotatePcs (ty, root); best.exact = extra == 0 && miss == 0; }
        }
    }
    if (bs < 55) { best.root = best.type = -1; return best; }
    const int iv = ((bass - best.root) % 12 + 12) % 12;
    best.inversion = iv == 0 ? 0 : (iv <= 4 && iv >= 3) ? 1 : (iv >= 6 && iv <= 8) ? 2 : iv >= 9 ? 3 : 0;
    return best;
}
std::string chordName (const ChordInfo& c) {
    if (c.root < 0) return "";
    static const char* n[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    std::string s = std::string (n[c.root]) + kTypes[c.type].suffix; if (c.bass != c.root) s += std::string ("/") + n[c.bass]; return s;
}
uint16_t scaleMask (int i, const float* user) {
    static const uint16_t s[] = { m ({0,2,4,5,7,9,11}), m ({0,2,3,5,7,8,10}), m ({0,2,3,5,7,8,11}), m ({0,2,3,5,7,9,11}), m ({0,2,3,5,7,9,10}), m ({0,1,3,5,7,8,10}),
        m ({0,2,4,6,7,9,11}), m ({0,2,4,5,7,9,10}), m ({0,1,3,5,6,8,10}), 0xFFF };
    if (i < 10) return s[i < 0 ? 0 : i];
    uint16_t r = 0; for (int k = 0; k < 12; ++k) if (user[k] > 0.5f) r = (uint16_t) (r | (1 << k)); return r ? r : (uint16_t) 0xFFF;
}
}
