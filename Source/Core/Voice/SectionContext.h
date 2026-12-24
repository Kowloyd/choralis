#pragma once
#include "../Engines/Vowels.h"
#include "../Params/ParamTable.h"
namespace choralis {
// Live performance controllers, written on the audio thread only.
struct Expression {
    float bend[17] = {}, pressure[17] = {}, timbre[17] = {}, poly[128] = {}, wheel = 0, expr = 1;
    Expression() { for (auto& t : timbre) t = 0.5f; }
};
// Everything a voice needs for one control chunk.
struct SectionContext {
    const float* p = nullptr;  const float* g = nullptr;  const Expression* ex = nullptr;
    float sr = 48000; int n = 32; double bpm = 90; int section = 0, singers = 4;
    float mVowel = 0, mPitchCt = 0, mForm = 0, mBreath = 0, mEns = 0, mSpec = 0, mHarm = 0;   // Animator + Evolution
    float seqVowel = 0, seqVowelAmt = 0, seqBreath = 0, seqDyn = 1, seqBright = 0;
    CharacterProfile ch {};
    double time = 0;
};
struct NoteSpec { int note = 60; float vel = 0.8f; int ch = 0, src = 60; bool glide = false, tie = false; };
}
