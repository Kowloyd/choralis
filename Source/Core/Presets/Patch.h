// Patch = complete instrument state. Also text (de)serialisation shared by plugin, presets and tests.
#pragma once
#include <bitset>
#include <string>
#include "../Modulation/Modulators.h"
namespace choralis {
constexpr int kStateVersion = 1;
struct Patch { std::string name = "Init Choir", category = "User"; ParamArray v = defaultParams(); ModSlots mod = defaultMacroMap(); };
using LockSet = std::bitset<(size_t) kParams>;
enum class PatchScope { Full, Section, Sequencer };
std::string writePatch (const Patch&, PatchScope = PatchScope::Full, int section = 0);
// Applies onto 'p'. Unknown ids are skipped, missing ids keep their current value. Section/sequencer files load into 'section'.
bool readPatch (const std::string& text, Patch& p, int section = 0);

struct PresetInfo { const char* name; const char* category; };
int factoryCount(); PresetInfo factoryInfo (int); Patch factoryPatch (int);
const std::vector<std::string>& factoryCategories();

enum class RandomScope { Global, Section, Engine, Sequencer, Vowel, Animator };
void randomise (Patch&, RandomScope, int section, uint32_t seed, const LockSet& locks, float amount = 1.0f);
Patch morph (const Patch& a, const Patch& b, const Patch& c, const Patch& d, float x, float y);   // bilinear, type-aware
}
