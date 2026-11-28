/* SPDX-License-Identifier: GPL-3.0-only */
/* Original BongSynth oscillator, interaction, drive and filter. Included by
 * synth.c after its private control-index contract. No platform dependency. */
#include "bongsynth_tables.h"
#include "bongsynth_waves.h"

typedef struct {
    uint32_t ph[3], seed, age;
    float integrator[2];
    uint8_t note;
} voice_t;

typedef struct {
    uint32_t inc;
    int32_t pitch16, fine, amp0, amp1, cutoff, shape;
} vmod_t;

GM_INLINE float bs_limit(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
GM_INLINE float bs_abs(float x) { return x < 0 ? -x : x; }
/* Inputs are bounded by the voice stage before conversion to an integer. */
GM_INLINE float bs_floor(float x) {
    float z = (float)(int32_t)x;
    return z - (z > x ? 1.0f : 0.0f);
}
GM_INLINE int32_t clamp(int32_t x, int32_t lo, int32_t hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}
GM_INLINE int32_t mulq16(int32_t x, uint32_t gain)
{
    /* A synthesizer lane can exceed 16 bits. Split at bit 8 so this does
       not need a library 64-bit multiply even on the FM-1. */
    return ((x >> 8) * (int32_t)gain + (((x & 255) * (int32_t)gain) >> 8)) >> 8;
}
GM_INLINE uint32_t pitch_inc(uint32_t p)
{
    uint32_t octave = (p + 64) / 192;
    return bs_high_octave[p + 64 - octave * 192] >> (10 - octave);
}
GM_INLINE int32_t bs_lookup(const int16_t *table, uint32_t phase)
{
    uint32_t a = phase >> 23, t = (phase >> 15) & 255;
    int32_t first = table[a];
    return first + ((table[(a+1)&511] - first)*(int32_t)t >> 8);
}
GM_INLINE const int16_t *bs_bank(uint32_t inc)
{
    uint32_t edge = 5356535; /* 55 Hz at 44.1 kHz, in turns/sample Q32. */
    unsigned bank = 0;
    while (bank < 8 && inc > edge) { edge <<= 1; ++bank; }
    return bs_saws[bank];
}
GM_INLINE int32_t bs_pulse(const int16_t *table, uint32_t p, uint32_t width)
{
    return ((bs_lookup(table,p) - bs_lookup(table,p+width)) * 187) >> 8;
}
GM_INLINE int32_t bs_osc(int wave, const int16_t *bank, uint32_t phase, uint32_t width)
{
    switch (wave) {
    case 0: case 5: return bs_lookup(bank, phase);
    case 1: width = 0x80000000u; /* square shares the displaced saws */
        /* fall through */
    case 4: return bs_pulse(bank,phase,width);
    case 2: {
        uint32_t t = phase >> 16;
        return (int32_t)((t < 32768 ? t : 65535-t) << 1) - 32767;
    }
    case 6: case 3: default: return bs_lookup(bs_sine, phase);
    }
}
GM_INLINE float bs_shape(float x, float depth, int type, float bias)
{
    float z = x * (1.0f + 7.0f*depth) + bias;
    float wet;
    switch (type) {
    case 0: {
        /* Triangle fold. Center it so an unbiased fold is odd-symmetric. */
        float turn = z + 1.0f;
        turn -= 4.0f * bs_floor(turn * 0.25f);
        wet = turn < 2.0f ? turn - 1.0f : 3.0f - turn;
        break;
    }
    case 1: wet = bs_limit(z, -0.65f, 0.65f); break;
    case 2: wet = bs_abs(z) * 0.20f - 0.45f; break;
    default: {
        float steps = 2.0f + 32.0f*(1.0f-depth);
        wet = bs_floor(x*steps + 0.5f) / steps;
        break;
    }
    }
    return x + depth*(wet-x);
}
GM_INLINE float bs_soft(float x)
{
    /* Smooth monotonic shoulder without division or a copied tanh LUT. */
    float s = bs_limit(x,-1.5f,1.5f);
    return s*(1.0f - (4.0f/27.0f)*s*s);
}

GM_INLINE float bs_acid_drive(float x) {
    float index = bs_limit(bs_abs(x) * 64.0f, 0.0f, 128.0f);
    unsigned i = (unsigned)index;
    float a = bs_acid_sat[i];
    if (i < 128) a += (bs_acid_sat[i+1]-a)*(index-(float)i);
    return (x < 0 ? -a : a)*(1.0f/32768);
}

/* One renderer for every voice. Oscillator shape is data, never an engine
 * selector. The three phases, filter state and PRNG are all voice-local. */
GM_RAM static __attribute__((noinline)) void bs_render(const track_t *track, voice_t *state,
                                                int32_t *out, const vmod_t *m, int slide)
{
    const int16_t *p = track->p;
    int wave = p[P_E0], wave_b = p[P_WAVE2] ? p[P_WAVE2]-1 : wave;
    float ab = (float)p[P_E2]*(1.0f/127);
    float ring = (float)p[P_RING]*(1.0f/127);
    unsigned pm = (unsigned)p[P_FM] * 310u;
    int sync = wave == 5;
    /* Preserve the original audition's voiced Acid response on tied saws.
       All oscillator combinations and modulation remain available. */
    int acid = wave == 0 && slide;
    int noise = p[P_E3], shape = p[P_SHA], kind = p[P_SHT];
    float depth = (float)shape*(1.0f/127), bias = (float)p[P_BIAS]*(1.0f/64);
    float gr = (float)p[P_E6]*(1.0f/127), sub = (float)p[P_SUB]*(0.7f/127);
    float s1=state->integrator[0], s2=state->integrator[1];
    float cutoff = (float)clamp(p[P_E4]*256 + m->cutoff +
                                p[P_E7]*(m->pitch16-960)/16, 0, 127*256)*(1.0f/256);
    unsigned ci = (unsigned)cutoff, next = ci < 127 ? ci + 1 : ci;
    float g = bs_cutoff[ci] + (bs_cutoff[next]-bs_cutoff[ci])*(cutoff-(float)ci);
    /* Zero-delay feedback state-variable filter, bilinear integration.
       Precompute the matrix for this control block. */
    float resonance = (float)p[P_E5]*(1.0f/127);
    float k = 1.85f - 1.68f*resonance;
    float a1 = 1.0f/(1.0f + g*(g+k)), a2 = g*a1, a3 = g*a2;
    uint32_t inc = m->inc, inc_b = inc;
    uint32_t a = state->ph[0], b = state->ph[1], c = state->ph[2], rng = state->seed;
    if (p[P_INTV] || p[P_O2] || p[P_E1] || sync) {
        int n = clamp(m->pitch16 + p[P_INTV]*16 + p[P_O2] + (sync ? 192 : 0),0,2047);
        inc_b = pitch_inc((uint32_t)n);
        /* Fine is in 1/4096 of frequency; detune reaches ~50 cents. */
        inc_b += (uint32_t)((int32_t)(inc_b >> 12)*(m->fine+p[P_E1]));
        if (inc_b > 0x7fffffffu) inc_b = 0x7fffffffu;
    }
    const int16_t *ba = bs_bank(inc), *bb = bs_bank(inc_b);
    uint32_t width = (uint32_t)clamp(3187671+(m->shape-16384)*64,671089,7717519) << 9;
    int has_b = ab > 0.0f || ring > 0.0f || pm || sync;
    if (wave == 6) sub += .42f;
    if (acid) sub += .17f;
    if (!rng) rng = 0x75e994bdu ^ (state->age | 1u);
    float env = (float)m->amp0*(1.0f/32767),
          ramp = (float)(m->amp1-m->amp0)*(1.0f/(32767*SYN_CTL));
#ifndef BS_FORCE_GENERIC
    // Specialize the hot, feature-light blocks of this same renderer. Keep
    // identical phase, filter and amplitude math; do not dispatch by preset.
#define BS_FAST_LP(SOURCE) do { \
    for (unsigned j=0; j<SYN_CTL; ++j) { \
        a += inc; b += inc_b; c += inc >> 1; \
        SOURCE \
        float hp = x - s2; \
        float band = a1*s1 + a2*hp; \
        float low = s2 + a2*s1 + a3*hp; \
        s1 = 2.0f*band - s1; \
        s2 = 2.0f*low - s2; \
        env += ramp; \
        out[j] += (int32_t)(bs_limit(low,-2.0f,2.0f)*env*65536.0f); \
    } \
    goto write_voice; \
} while (0)
    if (!p[P_FTYPE] && !shape && !noise && ring == 0.0f) {
        if (acid && !has_b) {
            float sub_gain = sub*(1.0f/32768), pre = 1.20f + .95f*gr;
            BS_FAST_LP(
                float x = (float)bs_lookup(ba,a)*(1.0f/32768);
                x += (float)bs_lookup(bs_sine,c)*sub_gain;
                x = bs_acid_drive(x*pre);
            );
        }
        if (wave == 4 && wave_b == 4 && ab > 0.0f && pm == 0 && sub == 0.0f && gr == 0.0f) {
            BS_FAST_LP(
                float va = (float)bs_pulse(ba,a,width)*(1.0f/32768);
                float vb = (float)bs_pulse(bb,b,width)*(1.0f/32768);
                float x = va + ab*(vb-va);
            );
        }
        if (wave == 3 && wave_b == 3 && ab == 0.0f && sub == 0.0f && gr == 0.0f) {
            if (pm) {
                BS_FAST_LP(
                    uint32_t offset = (uint32_t)bs_lookup(bs_sine,b)*pm;
                    float x = (float)bs_lookup(bs_sine,a+offset)*(1.0f/32768);
                );
            } else {
                BS_FAST_LP(float x = (float)bs_lookup(bs_sine,a)*(1.0f/32768););
            }
        }
    }
#undef BS_FAST_LP
#endif
    for (unsigned j=0; j<SYN_CTL; ++j) {
        a += inc;
        b += inc_b;
        if (sync && a < inc) b = 0;
        c += inc >> 1;
        int32_t osc_b = has_b ? bs_osc(wave_b,bb,b,width) : 0;
        /* Signed modulation converted modulo 2^32, including negative phase. */
        uint32_t mod = (uint32_t)osc_b * pm;
        int32_t osc_a = sync ? (pm ? bs_osc(wave_b,bb,b+mod,width) : osc_b) : bs_osc(wave,ba,a+mod,width);
        float va = (float)osc_a*(1.0f/32768), vb = (float)osc_b*(1.0f/32768);
        float x = va + ab*(vb-va);
        if (ring > 0.0f) x += ring*(va*vb-x);
        if (sub > 0.0f) x += (float)bs_lookup(bs_sine,c)*(sub*(1.0f/32768));
        if (noise) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            x += ((float)(rng>>16)-32768.0f)*(noise*(0.8f/(127*32768)));
        }
        if (acid) x = bs_acid_drive(x*(1.20f + .95f*gr));
        else if (gr > 0.0f) x = bs_soft(x*(1.0f + 2.8f*gr));
        if (shape && !p[P_SHPOS]) x = bs_shape(x,depth,kind,bias);
        float hp = x - s2;
        float band = a1*s1 + a2*hp;
        float low = s2 + a2*s1 + a3*hp;
        s1 = 2.0f*band - s1;
        s2 = 2.0f*low - s2;
        float y = p[P_FTYPE] == 0 ? low : p[P_FTYPE] == 1 ? band : x-k*band-low;
        if (shape && p[P_SHPOS]) y = bs_shape(y,depth,kind,bias);
        env += ramp;
        out[j] += (int32_t)(bs_limit(y,-2.0f,2.0f)*env*65536.0f);
    }
#ifndef BS_FORCE_GENERIC
write_voice:
#endif
    state->ph[0]=a; state->ph[1]=b; state->ph[2]=c; state->seed=rng;
    /* Keep idle filter state out of the subnormal range. */
    state->integrator[0] = bs_abs(s1) < 1.e-19f ? 0 : s1;
    state->integrator[1] = bs_abs(s2) < 1.e-19f ? 0 : s2;
}
