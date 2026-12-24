#pragma once
#include <cstdint>
#include <string>
namespace choralis {
struct ChordInfo { int root = -1, type = -1, bass = 0, inversion = 0; uint16_t mask = 0; bool exact = false; };
struct ChordType { const char* suffix; uint16_t mask; const char* family; };
const ChordType* chordTypes (int& count);
// pcs = 12-bit pitch-class set of the sounding notes, bass = lowest pitch class
ChordInfo recogniseChord (uint16_t pcs, int bass);
std::string chordName (const ChordInfo&);
constexpr uint16_t rotatePcs (uint16_t m, int by) { by = ((by % 12) + 12) % 12; return (uint16_t) (((m << by) | (m >> (12 - by))) & 0xFFF); }
uint16_t scaleMask (int scaleIndex, const float* userToggles);      // relative to key
}
