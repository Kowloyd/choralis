// CHORALIS core - declarative parameter model. No JUCE dependency.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace choralis {

enum class Kind : uint8_t { Lin, Log, Int, Choice, Bool };
enum class Group : uint8_t { Mix, Voice, Range, Filter, Vowel, Formant, Regions, Additive, Harmonics, Breath, Texture,
    Human, Env1, Env2, Glide, Legato, Phaser, Chorus, Arp, Seq, Steps, Master, Harmony, UserScale, Animator,
    Evolution, Routing, Delay, Reverb, Macro, Midi, Morph, Count };

constexpr int kSections = 4, kVoices = 16, kSteps = 16, kModSlots = 64;

namespace G { enum Id : int {
#define P(e,...) e,
#include "GlobalParams.def"
#undef P
Count }; }

namespace S { enum Id : int {
#define P(e,...) e,
#include "SectionParams.def"
#undef P
BaseCount }; }

enum StepField : int { StOn, StPitch, StGate, StVel, StGlide, StProb, StAccent, StTie, StVowel, StOrder, StBreath, StDyn, StBright, StFields };
constexpr int kSecParams = S::BaseCount + kSteps * StFields;
constexpr int kParams    = G::Count + kSections * kSecParams;

constexpr int secParam (int sec, int id)              { return G::Count + sec * kSecParams + id; }
constexpr int stepId   (int step, int field)          { return S::BaseCount + step * StFields + field; } // section-relative
constexpr int sectionOf (int index)                   { return index < G::Count ? -1 : (index - G::Count) / kSecParams; }
constexpr int relativeOf (int index)                  { return index < G::Count ? index : (index - G::Count) % kSecParams; }

struct ParamInfo {
    std::string id, name, unit;
    float min = 0, max = 1, def = 0;
    Kind kind = Kind::Lin;
    Group group = Group::Mix;
    std::vector<std::string> choices;
    bool automatable = true;

    float toPlain (float norm) const;
    float toNorm  (float plain) const;
    float clamp   (float plain) const;
    std::string text (float plain) const;
    int steps() const { return kind == Kind::Lin || kind == Kind::Log ? 0 : (int) (max - min) + 1; }
};

const std::vector<ParamInfo>& paramTable();
int findParam (const std::string& id);          // -1 when unknown
const char* sectionName (int sec);
const char* groupName (Group g);
std::string noteName (int midi);

using ParamArray = std::array<float, (size_t) kParams>;
ParamArray defaultParams();

} // namespace choralis
