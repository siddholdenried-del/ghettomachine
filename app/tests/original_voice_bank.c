/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include <math.h>
#include <stdio.h>

static int render(int p)
{
    int8_t knobs[SP_NUM];
    float l[SYN_CTL], r[SYN_CTL], rv[SYN_CTL], dl[SYN_CTL];
    int mono = syn_preset(p, knobs);
    float pk = 0.0f;
    syn_kill();
    syn_sound(1, knobs);
    syn_level(1, 0.40f);
    syn_mixer(1,64,0.0f,0.0f);
    for (int i = 0; i < (mono ? 1:4); ++i)
        syn_note_on(1, 57+i*5, 0.6f, 5000, mono);
    for (int b=0; b<420; ++b) {
        syn_prepare();
        syn_half(0);
        syn_half(1);
        syn_mix(l,r,rv,dl);
        for (int i=0; i<SYN_CTL; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i])) return 0;
            float m=fmaxf(fabsf(l[i]),fabsf(r[i]));
            pk=fmaxf(pk,m);
        }
    }
    if (pk<0.001f || pk>9.0f) {
        fprintf(stderr,"%s: unexpected peak %g\n",syn_preset_name(p),(double)pk);
        return 0;
    }
    return 1;
}
int main(void) {
    syn_init();
    for (int p=0; p<syn_presets(); ++p)
        if (!render(p)) { fprintf(stderr,"FAIL: preset %d\n",p); return 1; }
    printf("%d factory presets passed finite, sounding mono/chord and release smoke\n",syn_presets());
    return 0;
}
