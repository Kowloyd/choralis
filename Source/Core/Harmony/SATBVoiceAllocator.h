// Optimal assignment of held notes to S/A/T/B by dynamic programming over a musical cost function.
#pragma once
#include <array>
namespace choralis {
struct SectionRange { int lo = 48, hi = 72; bool enabled = true; };
struct AllocNote { int note; int current; bool locked; };       // current: section already singing it or -1; locked: moving it would be audible
struct AllocConfig { std::array<SectionRange, 4> range; std::array<int, 4> previous { -1, -1, -1, -1 }; float leading = 0.7f; bool crossing = true; int priority = 2; };
class SATBVoiceAllocator {
public:
    static constexpr int kMax = 64;
    // notes must be sorted high -> low. Writes a section index per note (-1 when no section is enabled).
    static void assign (const AllocNote* notes, int count, const AllocConfig&, int* out);
    static float suitability (int note, const SectionRange&);
};
}
