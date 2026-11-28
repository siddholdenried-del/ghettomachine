/* SPDX-License-Identifier: GPL-3.0-only */
#include "master.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum { N = 4096 };
static float l[N], r[N], x[N], y[N];

static void tone(float hz, float amp)
{
    for (int i=0; i<N; ++i) {
        l[i] = amp * sinf(i * hz * (6.283185307179586f/44100.f));
        r[i] = -0.5f*l[i];
    }
}

static float amplitude(const float *s)
{
    float v=0;
    for (int i=N/2; i<N; ++i) v=fmaxf(v,fabsf(s[i]));
    return v;
}

int main(void)
{
    master_t m, other;
    assert(MST_NPARAMS==17 && MST_THRESH==0 && MST_DJF==13 && MST_LREL==16);
    master_init(&m);
    master_set(&m,MST_LIMIT,0);
    master_set(&m,MST_MODE,1);
    master_set(&m,MST_CUTOFF,34);
    master_set(&m,MST_RATIO,7);
    master_bypass(&m,1);
    tone(1000.f,0.3f);
    memcpy(x,l,sizeof x);
    memcpy(y,r,sizeof y);
    master_process_st(&m,l,r,N,1.f);
    if (memcmp(l,x,sizeof l)||memcmp(r,y,sizeof r)) {
        fputs("old master filter stays in path during full bypass\n",stderr);
        return 1;
    }

    int mode;
    for (mode=1; mode<=3; ++mode) {
        float amp[3];
        for (int f=0; f<3; ++f) {
            master_init(&m);
            master_set(&m,MST_MODE,mode);
            master_set(&m,MST_RESO,0);
            master_set(&m,MST_CUTOFF,80);
            tone(f==0?100.f:f==1?1700.f:9000.f,0.5f);
            memset(r,0,sizeof r);
            master_pre_st(&m,l,r,N);
            assert(amplitude(r)==0.f);
            amp[f]=amplitude(l);
        }
        assert(mode==1?amp[0]>4*amp[2]:mode==2?amp[1]>3*amp[0]&&amp[1]>2*amp[2]:amp[2]>4*amp[0]);
    }

    // Extreme LP/BP/HP sweeps while both channels carry distinct content.
    // This exercises the interpolated denominator near x=1 at 30 Hz.
    for(mode=1; mode<=3; ++mode) {
        master_init(&m);
        master_set(&m,MST_MODE,mode);
        master_set(&m,MST_RESO,127);
        for(int cut=0;cut<256;++cut) {
            master_set(&m,MST_CUTOFF,cut>127?255-cut:cut);
            for(int j=0;j<128;++j) {
                l[j]=0.25f*sinf((j+128*cut)*.004f);
                r[j]=0.25f*cosf((j+128*cut)*.3f);
            }
            master_pre_st(&m,l,r,128);
            for(int j=0;j<128;++j) {
                assert(isfinite(l[j])&&isfinite(r[j]));
                assert(fabsf(l[j])<8.f&&fabsf(r[j])<8.f);
            }
        }
    }

    master_init(&m);
    master_set(&m,MST_THRESH,76);
    master_set(&m,MST_RATIO,6);
    master_set(&m,MST_ATTACK,50);
    tone(177.f,0.8f);
    memcpy(x,l,sizeof x);
    memcpy(y,r,sizeof y);
    other=m;
    master_pre_st(&m,l,r,N);
    for(int i=0;i<N;i+=17) master_pre_st(&other,x+i,y+i,i+17>N?N-i:17);
    assert(amplitude(l)<0.40f);
    for(int i=0;i<N;++i) assert(fabsf(l[i]+2*r[i])<2e-6f && fabsf(l[i]-x[i])<2e-6f);
    printf("compressor settles to %.2f dBFS, stereo ratio and stream chunk invariance intact\n",20*log10f(amplitude(l)));

    master_init(&m);
    master_set(&m,MST_PUMP,127);
    master_set(&m,MST_PUMPSRC,PUMP_808);
    master_key(&m,0,1.f);
    for(int i=0;i<N;++i) l[i]=r[i]=0.4f;
    master_pre_st(&m,l,r,N);
    assert(fabsf(amplitude(l)-0.4f)<1e-6f);
    master_key(&m,1,1.f);
    for(int i=0;i<N;++i) l[i]=r[i]=0.4f;
    master_pre_st(&m,l,r,N);
    assert(l[4]>0.35f && l[600]<0.12f && l[N-1]>l[600]);

    master_init(&m);
    master_set(&m,MST_CEIL,10);
    tone(237.f,0.4f);
    memcpy(x,l,sizeof x);
    l[257]=4;
    r[257]=-2;
    static float l1[N], r1[N];
    memcpy(l1,l,sizeof l1); memcpy(r1,r,sizeof r1);
    other=m;
    master_post_st(&m,l,r,N);
    for(int i=0;i<N;i+=17) master_post_st(&other,l1+i,r1+i,i+17>N?N-i:17);
    assert(!memcmp(l,l1,sizeof l)&&!memcmp(r,r1,sizeof r));
    assert(l[64]==x[0] && l[256]==x[192]);
    assert(fabsf(l[321])<=0.891252f && l[321]>0.80f);
    for(int i=0;i<N;++i) assert(fabsf(l[i])<=0.891252f && fabsf(l[i]+2*r[i])<2e-6f);
    assert(m.lgr_view>1.f);
    puts("PASS: original master: exact bypass, LP/BP/HP, linked compression and pump, 64-sample linked limiter");
    return 0;
}
