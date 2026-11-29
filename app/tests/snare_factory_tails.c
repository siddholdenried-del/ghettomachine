/* SPDX-License-Identifier: GPL-3.0-only */
/* Build with the same DSP objects as drumengine_levels.c; reads actual dry trial
 * output. --raw writes 24 recipes × two velocities as float32 mono (average of L/R).
 * See drumengine_levels.c for the catalog/level checks. */
#define main catalog_main
#include "drumengine_levels.c"
#undef main
int main(int argc, char **argv) {
    FILE *raw = argc == 3 && !strcmp(argv[1], "--raw") ? fopen(argv[2], "wb") : NULL;
    if (argc > 1 && !raw) return 2;
    int fails = 0;
    puts("id,name,velocity,quiet_ms,late_over_strike_dB,high_over_full_dB,strike_rms,peak_dbfs");
    for (int r = 0; r < kit_preset_count(2); ++r) {
        for (int v = 0; v < 2; ++v) {
            const int vel = v ? 127 : 88;
            const int segment = 441, blocks = 86; /* ~500 ms, 10 ms RMS windows */
            double e[50] = {0}, peak = 0, high = 0, full = 0, low = 0;
            trial_init();
            if (r != trial_recipe(2)) trial_recipe_turn(2, r - trial_recipe(2));
            trial_hit(2, (float)vel / 127.0f);
            for (int b = 0; b < blocks; ++b) {
                trial_render(L, R, RV, DL, BL, 1, 0, 0);
                for (int i = 0; i < BL; ++i) {
                    const int s = b * BL + i, k = s / segment;
                    const float x = (L[i] + R[i]) * .5f;
                    double p = fmax(fabs(L[i]), fabs(R[i]));
                    if (p > peak) peak = p;
                    if (s < 30 * 44.1) {
                        low += .24805 * (x - low); /* 2 kHz one-pole high-band proxy */
                        high += (x-low)*(x-low); full += x*x;
                    }
                    if (k < 49) e[k] += (double)x*x / segment;
                    if (raw && fwrite(&x, sizeof x, 1, raw) != 1) return 2;
                }
            }
            double strike = fmax(e[0], fmax(e[1], e[2])), late = 0;
            int quiet = 0;
            for (int k = 0; k < 49; ++k) {
                if (e[k] > strike * 0.001) quiet = 10 * (k + 1); /* -30 dB below strike */
                if (k >= 10 && k < 30) late += e[k] / 20;
            }
            double ldb = 10 * log10(late/strike), hdb = 10 * log10(high/full);
            printf("%d,%s,%d,%d,%.2f,%.2f,%.6f,%.2f\n", r, kit_preset_name(2,r), vel, quiet, ldb, hdb, sqrt(strike), 20*log10(peak));
            if (!raw && r >= 12 && (quiet > (v ? 180 : 150) || ldb > -28 || hdb > -9))
                ++fails;
        }
    }
    if (raw) return fclose(raw) != 0;
    if (fails) fprintf(stderr, "FAIL: %d expanded snare renders exceed tail/noise targets\n", fails);
    return fails != 0;
}
