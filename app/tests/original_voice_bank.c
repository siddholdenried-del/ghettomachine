/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include <math.h>
#include <stdio.h>

static int render(int p, int samples)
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
        if (samples) {
            if (fwrite(l, sizeof *l, SYN_CTL, stdout) != SYN_CTL ||
                fwrite(r, sizeof *r, SYN_CTL, stdout) != SYN_CTL) return 0;
        }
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
int main(int argc, char** argv) {
    (void)argv;
    const int samples = argc > 1;
    syn_init();
    for (int p=0; p<syn_presets(); ++p)
        if (!render(p, samples)) { fprintf(stderr,"FAIL: preset %d\n",p); return 1; }
    if (!samples) printf("%d factory presets passed finite, sounding mono/chord and release smoke\n",syn_presets());
    return 0;
}
