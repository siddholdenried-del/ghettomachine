/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../v3/drum_bus.h"
#include "../v3/drum_bus_math.h"

static void near(const char *label, float got, float ref, float tol)
{
    if (!isfinite(got) || fabsf(got-ref)>tol) {
        fprintf(stderr, "%s: got %.8g, expected %.8g (+/-%g)\n", label, got, ref, tol);
        exit(1);
    }
}

int main(void)
{
    float max_exp=0, max_log=0, max_shaper=0;
    for (int j=-20000;j<=20000;++j) {
        const float x=(float)j*.001f, y=exp2f(x);
        float e=fabsf(drum_exp2(x)/y-1.f);
        float l=fabsf(drum_log2(y)-log2f(y));
        float t=fabsf(drum_tanh(x)-tanhf(x));
        max_exp=fmaxf(e,max_exp);
        max_log=fmaxf(l,max_log);
        max_shaper=fmaxf(t,max_shaper);
    }
    near("base-two gain error",max_exp,0,1.e-6f);
    near("base-two log error",max_log,0,3.e-6f);
    near("drive curve error",max_shaper,0,1.e-6f);
    printf("gain/log/drive max errors: %.9g, %.9g, %.9g\n",max_exp,max_log,max_shaper);
    enum { N=256 };
    float x[N], l[N], r[N], reverb[N], delay[N], *lanes[BUS_PADS]={x};
    BusMix m=bus_default_mix();
    DrumBus s;
    drum_bus_init(&s);
    for (unsigned j=0;j<N;++j) x[j]=1;
    m.dry_only=1;
    m.bus.level=m.pad[0].level=1;
    m.bus.reverb_send=m.bus.delay_send=.5f;
    m.pad[0].reverb=m.pad[0].delay=.25f;
    float max_pan=0;
    for (int i=0;i<128;++i) {
        m.pad[0].pan=(float)(i-64)/(i<64 ? 64.f : 63.f);
        drum_bus_render(&s,&m,lanes,NULL,1,l,r,reverb,delay,N);
        float far=.75f*cosf(1.5707963268f*fabsf(m.pad[0].pan));
        if (i==0 || i==127) far=0;
        float got=i<64?r[0]:l[0];
        max_pan=fmaxf(max_pan,fabsf(got-far));
        near("far pan",got,far,.00012f);
        near("near pan",i<64?l[0]:r[0],.75f,0);
        near("isolated reverb send",reverb[0],.09375f,0);
        near("isolated delay send",delay[0],.09375f,0);
    }
    m.dry_only=0; m.pad[0].pan=0; m.bus.transient_on=0;
    m.bus.threshold_db=-17.3f; m.bus.ratio=3.17f; m.bus.attack_ms=1; m.bus.makeup_db=4.7f;
    for (unsigned j=0;j<128;++j) drum_bus_render(&s,&m,lanes,NULL,1,l,r,reverb,delay,N);
    float threshold=powf(10,m.bus.threshold_db*.05f);
    float gain=powf(.75f/threshold,1.f/m.bus.ratio-1.f);
    near("linked steady compressor L",l[N-1],.75f*gain*powf(10,m.bus.makeup_db*.05f),.0003f);
    near("linked steady compressor R",r[N-1],l[N-1],0);
    near("compression meter",s.comp_gr_db,-20*log10f(gain),.006f);
    m.bus.ceiling_db=-5.3f;
    float ceiling=powf(10,m.bus.ceiling_db*.05f);
    for (unsigned j=0;j<N;++j) {l[j]=2; r[j]=-1;}
    drum_bus_limit_final(&s,&m,l,r,N);
    near("sample peak ceiling",l[0],ceiling,.0001f);
    near("limiter linked channel gain",r[0],-.5f*l[0],.0001f);
    near("limiter meter",s.limiter_gr_db,-20*log10f(ceiling*.5f),.006f);
    printf("128 pan positions and linked drum dynamics pass; max far-pan error %.9g FS\n",max_pan);
    return 0;
}
