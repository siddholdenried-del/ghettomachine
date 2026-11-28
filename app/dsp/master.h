/* SPDX-License-Identifier: GPL-3.0-only */
/* Original BongMaster linked dynamics and DJ filter. The pot ABI and order
 * are shared with project saves and the GhettoMachine front panel. */
#pragma once
#include <stdint.h>
#include "bong_param.h"

enum {
    MST_THRESH, MST_RATIO, MST_ATTACK, MST_RELEASE,     /* page COMP */
    MST_MAKEUP, MST_MIX, MST_PUMP, MST_PUMPSRC,         /* page COMP 2 */
    MST_MODE, MST_CUTOFF, MST_RESO, MST_LIMIT,          /* page FILTER (+ the limiter switch) */
    MST_COMP1, MST_DJF,                                 /* COMP and FILTER macro controls */
    MST_LGAIN, MST_CEIL, MST_LREL,                      /* GhettoMachine: the limiter's GAIN in, CEILING out, RELEASE */
    MST_NPARAMS
};
enum { PUMP_909, PUMP_808, PUMP_BOTH };

enum { MST_LA=64 };
typedef struct { float b0, b1, b2, a1, a2; } master_filter_coef_t;
typedef struct { float x1, x2, y1, y2; } master_filter_lane_t;
typedef struct {
    uint8_t pot[MST_NPARAMS];
    uint8_t comp_on, byp, packet, ramp_left, pump_left;
    float threshold, ratio_loss, ca, cr, makeup, blend, amount;
    float peak, knee_env, gr, gr_view;
    float pump, pump_start, pump_goal;
    float linear, step;
    master_filter_coef_t filt, goal;
    master_filter_lane_t left, right;
    float vol_cur, lg_cur, lgain, ceil_c, release;
    float low_gain, gain;
    int hold, la_pos;
    float la[MST_LA], la_r[MST_LA];
    float lgr_view;
} master_t;

/* the one-knob macros' pots: COMP 0 = off .. 127 (THRESH, RATIO, MAKEUP); FILTER 64 = off, under it a
 * low-pass sweeping down, over it a high-pass sweeping up (MODE, CUTOFF). The UI writes the same pots
 * into its mirror, so the details it lists are what plays */
void master_comp1_pots(int v, uint8_t *thresh, uint8_t *ratio, uint8_t *makeup);
void master_djf_pots(int v, uint8_t *mode, uint8_t *cutoff);

void master_init(master_t *m);
int master_nparams(void);
const bong_param_t *master_param(int i);
void master_set(master_t *m, int i, int value);
int master_get(const master_t *m, int i);
/* a kick was triggered (kit 0 = 909, 1 = 808; vel 0..1): the PUMP's key */
void master_key(master_t *m, int kit, float vel);
/* in place, mono: compressor, filter, volume (0..1+), limiter */
void master_process(master_t *m, float *x, int n, float volume);
/* Link the two dynamics detectors across L/R; run a separate filter on each channel.
 * Hook order is pre, then post, then master volume. Global bypass leaves the optional
 * safety limiter enabled but removes its make-up gain. */
void master_process_st(master_t *m, float *l, float *r, int n, float volume);
void master_pre_st(master_t *m, float *l, float *r, int n);                  /* the compressor, the filter */
void master_post_st(master_t *m, float *l, float *r, int n);                 /* GAIN, the limiter */
void master_volume_st(master_t *m, float *l, float *r, int n, float volume); /* the volume, gliding */
void master_bypass(master_t *m, int on);
/* the value of a pot in its unit, for the screen ("-12 dB", "4:1", "30 ms") */
void master_format(const master_t *m, int i, char *buf);
