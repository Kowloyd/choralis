// Minimal 4-lane float vector. SSE2 on x64, NEON on ARM64, scalar elsewhere - same results everywhere.
#pragma once
#include "Common.h"
#if defined(__ARM_NEON) || defined(_M_ARM64)
 #include <arm_neon.h>
#endif
namespace choralis {
struct F4 {
#if defined(__SSE2__) || defined(_M_X64)
    __m128 v; F4() : v (_mm_setzero_ps()) {} F4 (__m128 x) : v (x) {} F4 (float x) : v (_mm_set1_ps (x)) {}
    static F4 load (const float* p) { return _mm_loadu_ps (p); } void store (float* p) const { _mm_storeu_ps (p, v); }
    friend F4 operator+ (F4 a, F4 b) { return _mm_add_ps (a.v, b.v); } friend F4 operator- (F4 a, F4 b) { return _mm_sub_ps (a.v, b.v); } friend F4 operator* (F4 a, F4 b) { return _mm_mul_ps (a.v, b.v); }
    float sum() const { const __m128 s = _mm_add_ps (v, _mm_movehl_ps (v, v)); return _mm_cvtss_f32 (_mm_add_ss (s, _mm_shuffle_ps (s, s, 1))); }
#elif defined(__ARM_NEON) || defined(_M_ARM64)
    float32x4_t v; F4() : v (vdupq_n_f32 (0)) {} F4 (float32x4_t x) : v (x) {} F4 (float x) : v (vdupq_n_f32 (x)) {}
    static F4 load (const float* p) { return vld1q_f32 (p); } void store (float* p) const { vst1q_f32 (p, v); }
    friend F4 operator+ (F4 a, F4 b) { return vaddq_f32 (a.v, b.v); } friend F4 operator- (F4 a, F4 b) { return vsubq_f32 (a.v, b.v); } friend F4 operator* (F4 a, F4 b) { return vmulq_f32 (a.v, b.v); }
    float sum() const { return vaddvq_f32 (v); }
#else
    float v[4] = {}; F4() = default; F4 (float x) { for (auto& a : v) a = x; }
    static F4 load (const float* p) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; } void store (float* p) const { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
    friend F4 operator+ (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; } friend F4 operator- (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] -= b.v[i]; return a; } friend F4 operator* (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
    float sum() const { return v[0] + v[1] + v[2] + v[3]; }
#endif
};
} // namespace choralis
