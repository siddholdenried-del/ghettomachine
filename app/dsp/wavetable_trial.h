/* SPDX-License-Identifier: GPL-3.0-only */
/* Private FM-1 audition. Original wavetable saw, dual edge PWM and acid sine
 * sub + rational saturation. The instrument keeps its envelopes, slide,
 * control modulation and bounded fixed-point lowpass and output scale. No
 * additional voice pool, project field, per-sample division or allocation.
 */
#ifndef GM_CLASSIC_VOICE_ONLY
#include "wavetable_trial_tables.h"
GM_INLINE const int16_t *wt_bank(uint32_t inc)
{
    uint32_t edge = (uint32_t)((55ull << 32) / FS);
    unsigned b = 0;
    while (b < 8 && inc > edge) { ++b; edge <<= 1; }
    return wt_saws[b];
}
GM_INLINE int32_t wt_interp(const int16_t *row, uint32_t p)
{
    unsigned i = p >> 23;
    int32_t a = row[i], b = row[(i + 1) & 511];
    return a + (((b - a) * (int32_t)((p >> 8) & 32767)) >> 15);
}
GM_INLINE int32_t wt_pulse(const int16_t *row, uint32_t p, uint32_t width)
{
    /* Displacing a bandlimited saw produces edges and a width-dependent
       offset. The ideal table's mean is zero for every width. */
    return mulq15(wt_interp(row,p) - wt_interp(row,p+width), 23921);
}
GM_INLINE int32_t wt_acid_clip(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    int32_t i = a >> 9, y;
    if (i >= 128) y = wt_acid_sat[128];
    else y = wt_acid_sat[i] + (((wt_acid_sat[i+1] - wt_acid_sat[i]) * (a & 511)) >> 9);
    return x < 0 ? -y : y;
}
GM_INLINE int wt_mode(const int16_t *p, int legacy_slide, int noise)
{
    if (p[P_FM] || p[P_RING] || p[P_SHA] || p[P_WAVE2] || p[P_O2] || p[P_FTYPE] || noise)
        return 0;
    if (p[P_E0] == 0 && legacy_slide && !p[P_E2]) return 1;
    return p[P_E0] == 4 && !p[P_SUB] ? 2 : 0;
}
static __attribute__((noinline)) void wt_render(track_t *t, voice_t *v, int32_t *out, const vmod_t *m, int mode)
{
    const int16_t *p = t->p;
    uint32_t inc = m->inc, ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    const int16_t *table = wt_bank(inc);
    int32_t cut = (p[P_E4] << 8) + m->cutoff + (p[P_E7] * (v->pitch16 - 60 * 16) >> 4);
    int32_t ic1 = v->s[0], ic2 = v->s[1];
    unsigned i;
    tsvf_t flt;
    tsvf_coef(&flt,cut,p[P_E5]);
    if (mode == 1) {
        int32_t drive = 39600 + p[P_E6] * 300;
        int32_t sub = 5571 + p[P_SUB] * 120;
        for (i=0; i<SYN_CTL; ++i) {
            int32_t x, y;
            ph0 += inc;
            ph2 += inc >> 1;
            x = wt_interp(table, ph0) + mulq15(sine_i(ph2),sub);
            x = wt_acid_clip(((x >> 2) * drive) >> 13);
            y = soft_knee(tsvf_lp(&flt,x >> 1,&ic1,&ic2),16000);
            out[i] += 2 * voice_amp(y * 2,m,i);
        }
        ph1 += inc * SYN_CTL;
    } else {
        uint32_t inc2 = p[P_E1] || p[P_INTV] ? cents_inc(clamp(m->pitch16 + p[P_INTV]*16,0,2047),p[P_E1],m->fine) : inc;
        const int16_t *table2 = wt_bank(inc2);
        /* Shift the pulse centre to the audition's 38%; keep the knob and
           every modulation route, saturating into a useful physical duty. */
        uint32_t width = (uint32_t)clamp(3187671 + (m->shape-(64<<8))*64, 671089, 7717519) << 9;
        int32_t b_gain = p[P_E2]*258, a_gain = 32767-b_gain;
        int32_t drive = 32768 + p[P_E6]*512;
        for (i=0; i<SYN_CTL; ++i) {
            int32_t x, y;
            ph0 += inc;
            ph1 += inc2;
            x = mulq15(wt_pulse(table, ph0, width),a_gain);
            if (b_gain) x += mulq15(wt_pulse(table2,ph1,width),b_gain);
            if (p[P_E6]) x = softclip(((x >> 2) * (drive >> 2)) >> 11);
            y = soft_knee(tsvf_lp(&flt,x >> 1,&ic1,&ic2),16000);
            out[i] += 2 * voice_amp(y * 2,m,i);
        }
        ph2 += (inc >> 1) * SYN_CTL;
    }
    v->ph[0] = ph0; v->ph[1] = ph1; v->ph[2] = ph2;
    v->s[0] = ic1; v->s[1] = ic2;
}
#endif
