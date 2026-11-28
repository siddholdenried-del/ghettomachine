/* SPDX-License-Identifier: GPL-3.0-only */
/* BongDrums' bounded single-precision gain curves. These use elementary
 * series, with no math runtime or borrowed curve code. */
#ifndef BONGDRUMS_BUS_MATH_H
#define BONGDRUMS_BUS_MATH_H
#include <stdint.h>

static inline float drum_log2(float x)
{
    union { float f; uint32_t u; } bits = { .f = x };
    if (x <= 0.f) return -126.f;
    int octave = (int)((bits.u >> 23) & 255u) - 127;
    if (octave < -126) return -126.f;
    const unsigned segment = (bits.u >> 19) & 15u;
    /* Each row is {log2(1+i/16), 1/(1+i/16)}, computed from the
       uniform partition of the normalized IEEE 754 mantissa. */
    static const struct { float log, inv; } knots[16] = {
        { 0.00000000000e+00f, 1.00000000000e+00f },
        { 8.74628412503e-02f, 9.41176470588e-01f },
        { 1.69925001442e-01f, 8.88888888889e-01f },
        { 2.47927513444e-01f, 8.42105263158e-01f },
        { 3.21928094887e-01f, 8.00000000000e-01f },
        { 3.92317422779e-01f, 7.61904761905e-01f },
        { 4.59431618637e-01f, 7.27272727273e-01f },
        { 5.23561956057e-01f, 6.95652173913e-01f },
        { 5.84962500721e-01f, 6.66666666667e-01f },
        { 6.43856189775e-01f, 6.40000000000e-01f },
        { 7.00439718141e-01f, 6.15384615385e-01f },
        { 7.54887502163e-01f, 5.92592592593e-01f },
        { 8.07354922058e-01f, 5.71428571429e-01f },
        { 8.57980995128e-01f, 5.51724137931e-01f },
        { 9.06890595609e-01f, 5.33333333333e-01f },
        { 9.54196310387e-01f, 5.16129032258e-01f },
    };
    const float delta = (float)(bits.u & 0x7ffffu) * (1.f / 8388608.f) * knots[segment].inv;
    /* log(1+delta) through delta^4; 0 <= delta < 1/16. */
    float series = delta * (1.f + delta*(-.5f + delta*(1.f/3.f - .25f*delta)));
    return (float)octave + (knots[segment].log + (1.44269504089f * series));
}

static inline float drum_exp2(float x)
{
    if (x < -126.f) return 0.f;
    if (x > 127.f) x = 127.f;
    int octave = (int)x;
    float fraction = x - (float)octave;
    if (fraction > .5f) { ++octave; fraction -= 1.f; }
    if (fraction < -.5f) { --octave; fraction += 1.f; }
    union { uint32_t u; float f; } power = { .u = (uint32_t)(octave+127) << 23 };
    /* Six terms from exp(z), with |z| <= log(2)/2. */
    float z = fraction * .69314718056f;
    return power.f * (1.f + z*(1.f + z*(.5f + z*(1.f/6.f + z*(1.f/24.f + z*(1.f/120.f + z*(1.f/720.f)))))));
}

static inline float drum_db2lin(float db)
{
    return drum_exp2(db * .16609640474f);
}

static inline float drum_tanh(float x)
{
    float a = x < 0.f ? -x : x;
    if (a <= .5f) {
        /* Pade from the first odd powers of tanh: no exponential in the
           linear part of the clip curve. */
        float square = x*x;
        return x * (105.f + 10.f*square) / (105.f + square*(45.f + square));
    }
    if (a >= 9.f) return x < 0.f ? -1.f : 1.f;
    float e = drum_exp2(-2.88539008178f * a);   /* exp(-2a) */
    float y = (1.f-e)/(1.f+e);
    return x < 0.f ? -y : y;
}
#endif
