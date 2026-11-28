/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone single-precision math for the BongMaster control path.
 * Natural log via the odd series in (x-1)/(x+1), exponential via Taylor
 * after reduction to one octave. The hot sample path is linear arithmetic. */
#pragma once
#include "gm_ram.h"
#include <stdint.h>

GM_INLINE float bm_max(float x,float y) { return x>y?x:y; }
GM_INLINE float bm_min(float x,float y) { return x<y?x:y; }
GM_INLINE float bm_abs(float x) { return x<0?-x:x; }
GM_INLINE float bm_limit(float x,float lo,float hi) { return bm_min(bm_max(x,lo),hi); }
GM_INLINE float bm_clean(float x) { return bm_abs(x)<1e-20f?0.f:x; }
GM_INLINE float bm_pow2(float x)
{
    union { float f; uint32_t u; } octave;
    if(x<-80.f) return 0;
    if(x>80.f) x=80.f;
    int e=(int)x;
    if((float)e>x) --e;
    float z=(x-(float)e)*0.6931471805599453f;
    // remainder in [0, ln 2): truncate after z^6.
    float p=1.f+z*(1.f+z*(.5f+z*(1.f/6+z*(1.f/24+z*(1.f/120+z/720.f)))));
    octave.u=(uint32_t)(e+127)<<23;
    return octave.f*p;
}
GM_INLINE float bm_log2(float x)
{
    union { float f; uint32_t u; } sig;
    sig.f=bm_max(x,1e-20f);
    int octave=(int)(sig.u>>23)-127;
    sig.u=(sig.u&0x7fffffu)|0x3f800000u;
    float y=(sig.f-1.f)/(sig.f+1.f), y2=y*y;
    return (float)octave+2.88539008178f*y*
        (1.f+y2*(1.f/3+y2*(1.f/5+y2*(1.f/7+y2/9.f))));
}
GM_INLINE float bm_fromdb(float x) { return bm_pow2(x*.166096404744f); }
GM_INLINE float bm_todb(float x) { return bm_log2(x)*6.02059991328f; }
