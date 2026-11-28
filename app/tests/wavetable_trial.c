/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include "synth.h"

extern int syn_wavetable_trial_mode(int trk);
static void render(const char *name, int mode) {
    int p;
    int8_t v[SP_NUM];
    for (p=0; p<syn_presets(); ++p) {
        const char *a = syn_preset_name(p), *b=name;
        while (*a && *a==*b) { ++a; ++b; }
        if (!*a && !*b) break;
    }
    assert(p<syn_presets());
    syn_init();
    int mono=syn_preset(p,v);
    syn_sound(1,v);
#ifdef GM_CLASSIC_VOICE_ONLY
    assert(syn_wavetable_trial_mode(1)==0);
#else
    assert(syn_wavetable_trial_mode(1)==mode);
#endif
    syn_level(1, 1.0f);
    for (int i=0; i<(mono?1:8); ++i) syn_note_on(1, 45+i*4, .75f,-1,mono);
    float l[SYN_CTL], r[SYN_CTL], rev[SYN_CTL], dly[SYN_CTL];
    float peak=0;
    for (int i=0; i<640; ++i) {
        syn_prepare(); syn_half(0); syn_half(1); syn_mix(l,r,rev,dly);
        for (int j=0;j<SYN_CTL;++j) {
            assert(isfinite(l[j]));
            assert(fabsf(l[j])<8.0f);
            if (fabsf(l[j])>peak) peak=fabsf(l[j]);
            fwrite(&l[j],sizeof l[j],1,stdout);
        }
    }
    assert(peak>.02f);
    fprintf(stderr,"%s mode %d peak %.4f\n",name,mode,peak);
}
int main(void) {
    render("ACID SAW",1);
    render("PWM STRINGS",2);
    render("FM BELL",0);
    return 0;
}
