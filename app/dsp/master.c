/* SPDX-License-Identifier: GPL-3.0-only */
/* Original BongMaster: independent packet-peak dynamics, bilinear biquad,
 * scheduled kick gain, and a stereo-linked safety limiter. Parameter values
 * and macro-pot mappings remain the firmware's saved/UI contract. */
#include "master.h"
#include "master_math.h"

#define FS 44100.0f
enum { PACKET=16, PUMP_PACKETS=34 };

static const char *const RATIO_N[] = {"1:1", "1.5:1", "2:1", "3:1", "4:1", "6:1", "8:1", "12:1", "20:1", "INF"};
static const float RATIO_V[] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 20.0f, 1e6f};
static const char *const SRC_N[] = {"909", "808", "BOTH"};
static const char *const MODE_N[] = {"OFF", "LP", "BP", "HP"};
static const char *const ONOFF_N[] = {"OFF", "ON"};
static const bong_param_t MST_P[MST_NPARAMS] = {
    {"THRESH", 127, 95, 0},           /* -48 .. 0 dB: 95 = -12 dB */
    {"RATIO", 9, 0, RATIO_N},         /* 1:1 = off */
    {"ATTACK", 127, 60, 0},           /* 0.1 .. 100 ms, exponential: 60 = ~2.6 ms */
    {"RELEAS", 127, 60, 0},           /* 10 .. 1500 ms, exponential: 60 = ~110 ms */
    {"MAKEUP", 127, 0, 0},            /* 0 .. 24 dB */
    {"MIX", 127, 127, 0},             /* dry .. wet */
    {"PUMP", 127, 0, 0},              /* 0 .. 24 dB of kick-keyed ducking */
    {"PUMP BY", 2, 0, SRC_N},
    {"FILTER", 3, 0, MODE_N},
    {"CUTOFF", 127, 127, 0},
    {"RESO", 127, 20, 0},
    {"LIMIT", 1, 1, ONOFF_N},
    {"COMP", 127, 0, 0},              /* one knob over THRESH, RATIO, MAKEUP (0 = off) */
    {"FILTER", 127, 64, 0},           /* one knob over MODE, CUTOFF (64 = off) */
    {"GAIN", 24, 0, 0},               /* GhettoMachine: 0 .. +12 dB into the limiter, 0.5 dB a step */
    {"CEILING", 60, 3, 0},            /* 0 .. -6 dB, 0.1 dB a step: 3 = -0.3 dB */
    {"RELEASE", 127, 75, 0},          /* 10 .. 1000 ms, exponential: 75 = ~150 ms */
};

int master_nparams(void) { return MST_NPARAMS; }
const bong_param_t *master_param(int i) { return (i >= 0 && i < MST_NPARAMS) ? &MST_P[i] : 0; }

static float thresh_db(int p) { return -48.0f + 48.0f * (float)p / 127.0f; }
static float attack_ms(int p) { return 0.1f * bm_pow2((float)p * (9.966f / 127.0f)); }     /* 0.1 .. 100 */
static float release_ms(int p) { return 10.0f * bm_pow2((float)p * (7.229f / 127.0f)); }   /* 10 .. 1500 */
static float makeup_db(int p) { return 24.0f * (float)p / 127.0f; }
static float pump_db(int p) { return 24.0f * (float)p / 127.0f; }
static float lgain_db(int p) { return 0.5f * (float)p; }
static float ceil_db(int p) { return -0.1f * (float)p; }
static float lrel_ms(int p) { return 10.0f * bm_pow2((float)p * (6.644f / 127.0f)); }   /* 10 .. 1000 */

/* COMP x: the threshold falls (-4 .. -32 dB), the ratio climbs (1.5:1 .. 6:1), makeup follows (0.85 of
 * the reduction at the threshold, at most 24 dB); 3/4 is the factory's -24 dB, 4:1, +16 dB */
void master_comp1_pots(int v, uint8_t *thresh, uint8_t *ratio, uint8_t *makeup)
{
    static const float R[6] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f};
    float x = (float)v * (1.0f / 127.0f), thr = -4.0f - 28.0f * x, mk;
    int ri = v ? 1 + (int)(x * 4.0f + 0.5f) : 0;
    mk = ri ? bm_min(-thr * (1.0f - 1.0f / R[ri]) * 0.85f, 24.0f) : 0.0f;
    *thresh = (uint8_t)((thr + 48.0f) * (127.0f / 48.0f) + 0.5f);
    *ratio = (uint8_t)ri;
    *makeup = (uint8_t)(mk * (127.0f / 24.0f) + 0.5f);
}
void master_djf_pots(int v, uint8_t *mode, uint8_t *cutoff)
{
    if (v < 60) {                                     /* low-pass: right of 0, the cutoff falls to the left */
        *mode = 1;
        *cutoff = (uint8_t)(8 + v * 119 / 59);
    } else if (v > 68) {                              /* high-pass: the cutoff rises to the right */
        *mode = 3;
        *cutoff = (uint8_t)((v - 69) * 120 / 58);
    } else {
        *mode = 0;
        *cutoff = 127;
    }
}

static float frame_pole(float ms)
{
    // Exact 1/e frame decay, approximated from first principles in master_math.h.
    return bm_pow2(-1442.69504089f/(ms*FS));
}
static void tune_comp(master_t *m)
{
    int ratio=m->pot[MST_RATIO];
    m->threshold=thresh_db(m->pot[MST_THRESH]);
    m->ratio_loss=1.f-1.f/RATIO_V[ratio];
    m->ca=1.f-bm_pow2(-1442.69504089f*PACKET/(attack_ms(m->pot[MST_ATTACK])*FS));
    m->cr=1.f-bm_pow2(-1442.69504089f*PACKET/(release_ms(m->pot[MST_RELEASE])*FS));
    m->makeup=bm_fromdb(makeup_db(m->pot[MST_MAKEUP]));
    m->blend=(float)m->pot[MST_MIX]*(1.f/127);
    m->amount=pump_db(m->pot[MST_PUMP]);
    if(!m->amount) { m->pump=0; m->pump_left=0; }
    m->comp_on=(uint8_t)(ratio||m->amount);
}
static void tune_filter(master_t *m)
{
    // Bilinear transform of H(s)=1/(s²+s/Q+1), s/Q/(s²+s/Q+1),
    // or s²/(s²+s/Q+1). Low and high are unity in their passband.
    float freq=30.f*bm_pow2((float)m->pot[MST_CUTOFF]*(9.23f/127));
    float theta=3.141592653589793f*freq/FS, z=theta*theta;
    float sine=theta*(1.f+z*(-1.f/6+z*(1.f/120+z*(-1.f/5040+z/362880.f))));
    float cosine=1.f+z*(-.5f+z*(1.f/24+z*(-1.f/720+z/40320.f)));
    float t=sine/cosine, tt=t*t;
    float q=.5f+11.5f*(float)m->pot[MST_RESO]/127.f, damp=t/q;
    float d=1.f/(1.f+damp+tt);
    switch(m->pot[MST_MODE]) {
    case 1: m->goal=(master_filter_coef_t){tt*d,2.f*tt*d,tt*d,2.f*(tt-1.f)*d,(1.f-damp+tt)*d}; break;
    case 2: m->goal=(master_filter_coef_t){damp*d,0.f,-damp*d,2.f*(tt-1.f)*d,(1.f-damp+tt)*d}; break;
    case 3: m->goal=(master_filter_coef_t){d,-2.f*d,d,2.f*(tt-1.f)*d,(1.f-damp+tt)*d}; break;
    default: m->goal=(master_filter_coef_t){1.f,0,0,0,0}; break;
    }
}
static void tune_limit(master_t *m)
{
    m->lgain=bm_fromdb(lgain_db(m->pot[MST_LGAIN]));
    // A tenth dB of guard keeps dense peaks beneath the marked ceiling,
    // including the board's coarse peak display and final quantization.
    m->ceil_c=bm_fromdb(ceil_db(m->pot[MST_CEIL])-.1f);
    m->release=1.f-frame_pole(lrel_ms(m->pot[MST_LREL]));
}
void master_init(master_t *m)
{
    *m=(master_t){0};
    for(int i=0;i<MST_NPARAMS;++i) m->pot[i]=MST_P[i].def;
    m->low_gain=m->gain=m->linear=1.f;
    m->vol_cur=m->lg_cur=-1.f;
    tune_comp(m); tune_filter(m); tune_limit(m);
    m->filt=m->goal;
}
void master_bypass(master_t *m,int on)
{
    int byp=on!=0;
    if(byp==m->byp) return;
    m->byp=(uint8_t)byp;
    m->peak=m->knee_env=m->gr=m->gr_view=m->pump=0;
    m->packet=m->ramp_left=m->pump_left=0;
    m->linear=1.f;
    m->left=m->right=(master_filter_lane_t){0};
    m->lg_cur=byp?1.f:-1.f;
}
void master_set(master_t *m,int i,int v)
{
    if(i<0||i>=MST_NPARAMS) return;
    int old_mode=m->pot[MST_MODE], old_lim=m->pot[MST_LIMIT];
    m->pot[i]=(uint8_t)(v<0?0:v>MST_P[i].max?MST_P[i].max:v);
    if(i==MST_COMP1)
        master_comp1_pots(m->pot[i],&m->pot[MST_THRESH],&m->pot[MST_RATIO],&m->pot[MST_MAKEUP]);
    if(i==MST_DJF)
        master_djf_pots(m->pot[i],&m->pot[MST_MODE],&m->pot[MST_CUTOFF]);
    if(i<=MST_PUMPSRC||i==MST_COMP1) {
        int active=m->comp_on;
        tune_comp(m);
        if(!active||!m->comp_on) {
            m->peak=m->knee_env=m->gr=m->gr_view=0;
            m->packet=m->ramp_left=0; m->linear=1.f;
        }
    } else if(i==MST_MODE||i==MST_CUTOFF||i==MST_RESO||i==MST_DJF) {
        tune_filter(m);
        if(!old_mode) { m->filt=m->goal; m->left=m->right=(master_filter_lane_t){0}; }
    } else if(i>=MST_LGAIN) {
        tune_limit(m);
        if(i==MST_CEIL) m->low_gain=m->gain=1.f;
    } else if(old_lim!=m->pot[MST_LIMIT]) {
        m->hold=m->la_pos=0;
        m->low_gain=m->gain=1.f;
        for(int j=0;j<MST_LA;++j) m->la[j]=m->la_r[j]=0;
    }
}
int master_get(const master_t *m,int i) { return (i>=0&&i<MST_NPARAMS)?m->pot[i]:0; }
void master_key(master_t *m,int kit,float vel)
{
    int prefer=m->pot[MST_PUMPSRC];
    if(m->byp||!m->amount||(prefer!=PUMP_BOTH&&prefer!=kit)) return;
    m->pump_start=m->pump;
    m->pump_goal=m->amount*(.5f+.5f*bm_limit(vel,0,1));
    m->pump_left=PUMP_PACKETS;
}
GM_INLINE float curve(float over,float ratio_loss)
{
    // Rounded 4 dB knee: use a cubic shoulder below/at threshold, then
    // the regular ratio above. Both gain and slope match at transitions.
    float x=bm_limit((over+2.f)*.25f,0.f,1.f);
    return ratio_loss*(2.f*x*x*x*(2.f-x)+bm_max(over-2.f,0.f));
}
GM_INLINE float biquad(float x,master_filter_coef_t c,master_filter_lane_t *z)
{
    float y=bm_clean(c.b0*x+c.b1*z->x1+c.b2*z->x2-c.a1*z->y1-c.a2*z->y2);
    // Time-varying high-Q sweeps can briefly store far more energy than
    // a steady filter. Bound the feedback to +12 dBFS, above normal mix
    // peaks, before it can drive the downstream limiter for several beats.
    y=bm_limit(y,-4.f,4.f);
    z->x2=z->x1; z->x1=x;
    z->y2=z->y1; z->y1=y;
    return y;
}
GM_INLINE float slew(float a,float b,float rate)
{
    return bm_abs(a-b)<1e-5f?b:a+(b-a)*rate;
}

GM_RAM void master_pre_st(master_t *m,float *l,float *r,int n)
{
    int comp=m->comp_on, filter=m->pot[MST_MODE]!=0;
    if(m->byp||(!comp&&!filter)) return;
    float pk=m->peak, env=m->knee_env, rd=m->gr, grmax=0, duck=m->pump;
    float gain=m->linear, step=m->step;
    int packet=m->packet, ramp=m->ramp_left, rise=m->pump_left;
    if(comp) {
        float ratio=m->ratio_loss, th=m->threshold, mix=m->blend, adj=m->makeup;
        float ca=m->ca, cr=m->cr, start=m->pump_start, goal=m->pump_goal;
        for(int j=0;j<n;++j) {
            float a=l[j], b=r[j];
            pk=bm_max(pk,bm_max(bm_abs(a),bm_abs(b)));
            if(++packet==PACKET) {
                packet=0;
                // Decaying peak on the control grid, so a bass half-wave
                // cannot pull the target all the way back between crests.
                env=bm_max(pk,env*.957f);
                pk=0.f;
                float target=(ratio>0.f&&env>1e-8f)?curve(bm_todb(env)-th,ratio):0.f;
                rd=bm_clean(rd+(target-rd)*(target>rd?ca:cr));
                if(rise) {
                    float t=(float)(PUMP_PACKETS+1-rise)*(1.f/PUMP_PACKETS);
                    duck=start+(goal-start)*t*t*(3.f-2.f*t);
                    --rise;
                } else duck=bm_clean(duck*(1.f-cr));
                float drop=rd+duck;
                grmax=bm_max(grmax,drop);
                float wet=adj*bm_fromdb(-drop);
                step=(1.f+mix*(wet-1.f)-gain)*(1.f/PACKET);
                ramp=PACKET;
            }
            if(ramp) { gain+=step; --ramp; }
            l[j]=a*gain; r[j]=b*gain;
        }
        m->peak=pk; m->knee_env=env; m->gr=rd; m->pump=duck;
        m->packet=(uint8_t)packet; m->pump_left=(uint8_t)rise; m->ramp_left=(uint8_t)ramp;
        m->linear=gain; m->step=step;
        m->gr_view=bm_max(grmax,m->gr_view*.93f);
    }
    if(filter) {
        master_filter_coef_t c=m->filt, d=m->goal;
        master_filter_lane_t a=m->left,b=m->right;
        // The stable second-order coefficient region is convex, so a
        // small interpolation across the control packet cannot destabilize it.
        // 1.5 ms time constant preserves responsive tight sweeps.
        int moving=c.a1!=d.a1||c.a2!=d.a2||c.b0!=d.b0||c.b1!=d.b1||c.b2!=d.b2;
        for(int j=0;j<n;++j) {
            if(moving) {
                float err=bm_abs(d.a1-c.a1)+bm_abs(d.a2-c.a2)+bm_abs(d.b0-c.b0)
                          +bm_abs(d.b1-c.b1)+bm_abs(d.b2-c.b2);
                if(err<1e-6f) { c=d; moving=0; }
                else {
                    c.b0+=(d.b0-c.b0)*.015f; c.b1+=(d.b1-c.b1)*.015f; c.b2+=(d.b2-c.b2)*.015f;
                    c.a1+=(d.a1-c.a1)*.015f; c.a2+=(d.a2-c.a2)*.015f;
                }
            }
            l[j]=biquad(l[j],c,&a); r[j]=biquad(r[j],c,&b);
        }
        m->filt=c; m->left=a; m->right=b;
    }
}

GM_RAM void master_post_st(master_t *m,float *l,float *r,int n)
{
    float into=m->byp?1.f:m->lgain, lc=m->lg_cur<0?into:m->lg_cur;
    if(!m->pot[MST_LIMIT]) {
        if(m->byp) return; // No enabled safety limiter: true, undelayed bypass.
        for(int j=0;j<n;++j) {
            if(lc!=into) lc=slew(lc,into,.00227f);
            l[j]=bm_limit(l[j]*lc,-1.f,1.f); r[j]=bm_limit(r[j]*lc,-1.f,1.f);
        }
        m->lg_cur=lc;
        return;
    }
    float ceiling=m->ceil_c, low=m->low_gain, gain=m->gain, minimum=1.f;
    float rel=m->release;
    int pos=m->la_pos, hold=m->hold;
    for(int j=0;j<n;++j) {
        float a=l[j], b=r[j];
        if(lc!=into) { lc=slew(lc,into,.00227f); }
        if(lc!=1.f) { a*=lc; b*=lc; }
        float input=bm_max(bm_abs(a),bm_abs(b));
        // A stronger event always owns the full lookahead window; release
        // only after its delayed samples. Divide only on a larger peak.
        if(input*low>ceiling) {
            low=ceiling/bm_max(input,ceiling);
            hold=MST_LA;
        } else if(input>ceiling&&input*low>ceiling*.98f) hold=MST_LA;
        else if(hold>0) --hold;
        else low=slew(low,1.f,rel);
        gain=gain>low?slew(gain,low,.16f):low;
        float da=m->la[pos], db=m->la_r[pos];
        m->la[pos]=a; m->la_r[pos]=b;
        pos=(pos+1)&(MST_LA-1);
        float out=bm_max(bm_abs(da),bm_abs(db)), applied=gain;
        if(out*applied>ceiling) applied=ceiling/bm_max(out,ceiling);
        minimum=bm_min(minimum,applied);
        l[j]=da*applied; r[j]=db*applied;
    }
    m->lg_cur=lc; m->low_gain=low; m->gain=gain;
    m->la_pos=pos; m->hold=hold;
    m->lgr_view=bm_max(m->lgr_view*.93f,minimum<1.f?-bm_todb(minimum):0.f);
}

GM_RAM void master_volume_st(master_t *m,float *l,float *r,int n,float volume)
{
    float c=m->vol_cur<0.f?volume:m->vol_cur;
    if(c!=1.f||volume!=1.f)
        for(int j=0;j<n;++j) {
            if(c!=volume) c=slew(c,volume,.00227f);
            l[j]*=c; r[j]*=c;
        }
    m->vol_cur=c;
}
void master_process_st(master_t *m,float *l,float *r,int n,float volume)
{
    master_pre_st(m,l,r,n);
    master_post_st(m,l,r,n);
    master_volume_st(m,l,r,n,volume);
}
void master_process(master_t *m,float *x,int n,float volume)
{
    // Independent zero work area carries the duplicate mono lane through
    // the same stereo-linked algorithm; never alias channel state or data.
    for(int k=0;k<n;k+=32) {
        float r[32];
        int count=n-k<32?n-k:32;
        for(int j=0;j<count;++j) r[j]=x[k+j];
        master_process_st(m,x+k,r,count,volume);
    }
}

static void put_num(char *b, float v, int decimals, const char *unit)
{
    int neg = v < 0.0f, n = 0, i;
    char t[16];
    uint32_t scale = decimals ? 10u : 1u, u = (uint32_t)((neg ? -v : v) * (float)scale + 0.5f);
    if (decimals) {
        t[n++] = (char)('0' + u % 10u);
        t[n++] = '.';
        u /= 10u;
    }
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u);
    i = 0;
    if (neg)
        b[i++] = '-';
    while (n)
        b[i++] = t[--n];
    while (*unit)
        b[i++] = *unit++;
    b[i] = 0;
}

void master_format(const master_t *m, int i, char *b)
{
    if(i<0||i>=MST_NPARAMS) { *b=0; return; }
    int p = m->pot[i];
    switch (i) {
    case MST_THRESH: put_num(b, thresh_db(p), thresh_db(p) > -10.0f ? 1 : 0, "dB"); return;
    case MST_ATTACK: { float t = attack_ms(p); put_num(b, t, t < 10.0f ? 1 : 0, "ms"); return; }
    case MST_RELEASE: put_num(b, release_ms(p), 0, "ms"); return;
    case MST_LGAIN: b[0] = '+'; put_num(b + (p ? 1 : 0), lgain_db(p), 1, "dB"); return;
    case MST_CEIL: put_num(b, ceil_db(p), 1, "dB"); return;
    case MST_LREL: put_num(b, lrel_ms(p), 0, "ms"); return;
    case MST_MAKEUP: put_num(b, makeup_db(p), 1, "dB"); return;
    case MST_PUMP: put_num(b, pump_db(p), 1, "dB"); return;
    case MST_MIX: put_num(b, (float)p * (100.0f / 127.0f), 0, "%"); return;
    case MST_COMP1:
        if (!p) {
            b[0] = 'O'; b[1] = 'F'; b[2] = 'F'; b[3] = 0;
        } else
            put_num(b, (float)p * (100.0f / 127.0f), 0, "%");
        return;
    case MST_DJF: {                                   /* OFF, LP 40, HP 20: how far each way */
        int a = p < 60 ? (60 - p) * 100 / 60 : p > 68 ? (p - 68) * 100 / 59 : 0;
        b[0] = a ? (p < 60 ? 'L' : 'H') : 'O';
        b[1] = a ? 'P' : 'F';
        b[2] = a ? ' ' : 'F';
        b[3] = 0;
        if (a)
            put_num(b + 3, (float)a, 0, "%");
        return;
    }
    case MST_CUTOFF: {
        float fc = 30.0f * bm_pow2((float)p * (9.23f / 127.0f));
        if (fc >= 1000.0f)
            put_num(b, fc / 1000.0f, 1, "k");
        else
            put_num(b, fc, 0, "Hz");
        return;
    }
    default: {
        const bong_param_t *d = &MST_P[i];
        if (d->names) {
            const char *s = d->names[p];
            while ((*b = *s++) != 0)
                b++;
        } else
            put_num(b, (float)p, 0, "");
        return;
    }
    }
}
