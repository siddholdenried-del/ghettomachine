/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "bongmaster_tanh_table.h"

#define BM_PI 3.14159265358979323846f
#define BM_TAU (2.0f * BM_PI)
#ifdef BONG_MASTER_MATH_INLINE
#define BM_I static inline __attribute__((always_inline))
#else
#define BM_I static inline
#endif
typedef union { float f; uint32_t u; } mbus_bits_t;

BM_I float bm_limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
BM_I float bm_min(float a, float b) { return a < b ? a : b; }
BM_I float bm_max(float a, float b) { return a > b ? a : b; }
BM_I float bm_abs(float x) { return x < 0 ? -x : x; }
BM_I float bm_flush(float x) { return bm_abs(x) < 1.e-18f ? 0 : x; }

BM_I float bm_exp2(float x)
{
    if (x < -126.0f) return 0.0f;
    if (x > 127.0f) x = 127.0f;
    const int oct = (int)(x + (x < 0 ? -0.5f : 0.5f));
    const mbus_bits_t scale = {.u = ((uint32_t)(oct+127)) << 23};
    const float t = (x - (float)oct) * 0.6931471805599453f;
    /* exp(t) by the first eight Taylor terms, |t| <= ln(2)/2. */
    return scale.f * (1 + t*(1 + t*(0.5f + t*(1.f/6 + t*(1.f/24 +
           t*(1.f/120 + t*(1.f/720 + t/5040.f)))))));
}

BM_I float bm_log2(float x)
{
    mbus_bits_t b = {.f = x};
    if (x <= 0.0f || b.u < 0x00800000u) return -126.0f;
    int exp = (int)((b.u >> 23) & 255u) - 127;
    b.u = 0x3f800000u | (b.u & 0x007fffffu);
    /* ln(y)=2 atanh((y-1)/(y+1)); here |argument| <= 1/3. */
    const float z = (b.f-1.f)/(b.f+1.f), zz = z*z;
    return (float)exp + (2.88539008178f * z) *
           (1.f+zz*(1.f/3+zz*(1.f/5+zz*(1.f/7+zz*(1.f/9+zz/11.f)))));
}

BM_I float bm_gain(float db) { return bm_exp2(db * 0.16609640474f); }
BM_I float bm_exp(float x) { return bm_exp2(x * 1.4426950408889634f); }

BM_I float bm_sin(float x)
{
    /* The coefficient and curve callers stay within [-pi, 2pi]. Fold
       twice to evaluate the odd sine series only over [-pi/2, pi/2]. */
    if (x > BM_PI) x -= BM_TAU;
    if (x < -BM_PI) x += BM_TAU;
    if (x > BM_PI * .5f) x = BM_PI - x;
    if (x < -BM_PI * .5f) x = -BM_PI - x;
    float z = x*x;
    return x*(1.f+z*(-1.f/6+z*(1.f/120+z*(-1.f/5040+z*(1.f/362880+
             z*(-1.f/39916800+z/6227020800.f))))));
}

BM_I float bm_cos(float x) { return bm_sin(x + BM_PI*.5f); }
BM_I float bm_tan(float x) { return bm_sin(x) / bm_cos(x); }
BM_I float bm_sqrt(float x)
{
    if (x <= 1.e-38f) return 0;
    mbus_bits_t seed = {.f = x};
    seed.u = (seed.u >> 1) + 0x1fc00000u;
    float r = seed.f;
    for (int j=0; j<4; ++j) r = .5f*(r+x/r);
    return r;
}

BM_I float bm_tape_shape(float x)
{
    float a = bm_abs(x)*64.0f;
    if (a >= 512) return x < 0.0f ? -1.0f : 1.0f;
    unsigned i = (unsigned)a;
    float y = (float)bm_tape_curve[i];
    y += ((float)bm_tape_curve[i+1]-y)*(a-(float)i);
    return y*(x < 0 ? -1.0f/32767 : 1.0f/32767);
}
#undef BM_I
