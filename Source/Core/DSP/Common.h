// Shared, allocation-free DSP helpers.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#if defined(__SSE__) || defined(_M_X64)
 #include <immintrin.h>
#endif

namespace choralis {
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
constexpr int kMaxChunk = 128;                 // largest control chunk in samples

inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float ffloor (float x) { const float t = (float) (int32_t) x; return t > x ? t - 1 : t; }   // |x| < 2^31; avoids a libm call on baseline x64
inline float lerp (float a, float b, float t)   { return a + (b - a) * t; }
inline float dbToGain (float db)                { return db <= -47.9f ? 0.0f : std::exp (db * 0.115129255f); }
inline float smoothstep (float x)               { x = clampf (x, 0, 1); return x * x * (3 - 2 * x); }
inline float tanApprox (float x)                { const float x2 = x * x; return x * (15 - x2) / (15 - 6 * x2); } // < 0.6 % error up to 1.2 rad
// Fast approximations for control-rate maths (relative error below 1e-5, i.e. < 0.02 cent for pitch).
inline float fexp2 (float x) { x = clampf (x, -120, 120); const float fl = ffloor (x), f = x - fl; const float p = 1 + f * (0.69314718f + f * (0.24022651f + f * (0.05550357f + f * (0.00961813f + f * (0.00133336f + f * 0.00015469f))))); const int32_t b = ((int32_t) fl + 127) << 23; float e; std::memcpy (&e, &b, 4); return p * e; }
inline float slewCoef (float seconds, float n, float sr) { return 1.0f - fexp2 (-1.44269504f * n / (std::max (1.0e-4f, seconds) * sr)); }
inline float flog2 (float x) { int32_t b; std::memcpy (&b, &x, 4); int32_t e = (b >> 23) - 127; b = (b & 0x7FFFFF) | 0x3F800000; float m; std::memcpy (&m, &b, 4); if (m > 1.41421356f) { m *= 0.5f; ++e; } const float t = (m - 1) / (m + 1), t2 = t * t; return (float) e + t * (2.88539129f + t2 * (0.96179670f + t2 * (0.57707802f + t2 * 0.42f))); }
inline float fsin1 (float x) { x -= ffloor (x + 0.5f); x = x > 0.25f ? 0.5f - x : (x < -0.25f ? -0.5f - x : x); const float y = x * x; return x * (6.28318531f + y * (-41.3417022f + y * (81.6052493f + y * (-76.7058597f + y * 42.0586939f)))); }   // sin (2 pi x)
inline float fdb (float db) { return db <= -46.9f ? 0.0f : fexp2 (db * 0.166096405f); }
inline float softClip (float x)                 { x = clampf (x, -3, 3); return x * (27 + x * x) / (27 + 9 * x * x); }

struct Rng {
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t x) { s = x * 2654435761u + 0x9E3779B9u; if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi()  { return uni() * 2 - 1; }
    float gauss() { return (bi() + bi() + bi()) * 0.6f; }      // bounded bell curve, |x| <= 1.8
};
inline float hash01 (uint32_t a, uint32_t b) { uint32_t h = a * 374761393u + b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) >> 8) * (1.0f / 16777216.0f); }

// Bipolar LFO shapes, pure function of phase -> deterministic and host-lockable.
inline float lfoShape (int shape, double ph, uint32_t seed) {
    const double c = std::floor (ph); const float x = (float) (ph - c); const auto i = (uint32_t) (int64_t) c;
    switch (shape) {
        case 0: return std::sin (kTwoPi * x);
        case 1: return x < 0.25f ? 4 * x : (x < 0.75f ? 2 - 4 * x : 4 * x - 4);
        case 2: return x < 0.95f ? x / 0.95f * 2 - 1 : 1 - (x - 0.95f) * 40;
        case 3: return x < 0.05f ? x * 40 - 1 : 1 - (x - 0.05f) / 0.95f * 2;
        case 4: { const float a = hash01 (seed, i) * 2 - 1, b = hash01 (seed, i + 1) * 2 - 1; return lerp (a, b, smoothstep (x)); }
        default:{ const float a = hash01 (seed, i - 1) * 2 - 1, b = hash01 (seed, i) * 2 - 1; return lerp (a, b, smoothstep (x * 12)); }
    }
}
// Tempo divisions in quarter notes: 4 Bars ... 1/32
inline double divisionBeats (int i) { static const double d[] = { 16, 8, 4, 2, 1, 2.0/3, 0.5, 1.0/3, 0.25, 1.0/6, 0.125 }; return d[std::clamp (i, 0, 10)]; }

struct Svf { // topology-preserving state variable filter, stable under modulation
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
    void set (float fc, float q, float sr) { const float g = tanApprox (kPi * std::min (fc, sr * 0.38f) / sr); k = 1 / q; a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    float low (float x) { const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return v2; }
    float high (float x) { const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return x - k * v1 - v2; }
    void reset() { ic1 = ic2 = 0; }
};
struct OnePole { float z = 0, a = 1; void set (float fc, float sr) { a = 1 - std::exp (-kTwoPi * std::min (fc, sr * 0.45f) / sr); } float low (float x) { return z += a * (x - z); } float high (float x) { return x - low (x); } };

struct DelayLine { // power-of-two ring, allocated in prepare() only
    std::vector<float> b; int mask = 0, w = 0;
    void prepare (int n) { int s = 1; while (s < n + 4) s <<= 1; b.assign ((size_t) s, 0.0f); mask = s - 1; w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void push (float x) { b[(size_t) w] = x; w = (w + 1) & mask; }
    float tap (int d) const { return b[(size_t) ((w - d) & mask)]; }
    float read (float d) const { const int i = (int) d; const float f = d - (float) i; return lerp (tap (i), tap (i + 1), f); }
    int size() const { return mask; }
};

struct ScopedFlushDenormals {
#if defined(__SSE__) || defined(_M_X64)
    unsigned old; ScopedFlushDenormals() : old (_mm_getcsr()) { _mm_setcsr (old | 0x8040); } ~ScopedFlushDenormals() { _mm_setcsr (old); }
#elif defined(__aarch64__) && ! defined(_MSC_VER)
    uint64_t old; ScopedFlushDenormals() { __asm__ volatile ("mrs %0, fpcr" : "=r" (old)); const uint64_t v = old | (1ull << 24); __asm__ volatile ("msr fpcr, %0" :: "r" (v)); }
    ~ScopedFlushDenormals() { __asm__ volatile ("msr fpcr, %0" :: "r" (old)); }
#endif
};
} // namespace choralis
