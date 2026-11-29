/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const int historical = syn_old_presets();
    int n = syn_presets(), expected = historical ? SYN_FACTORY_V05_COUNT : SYN_FACTORY_COUNT;
    int8_t candidate[SP_NUM], other[SP_NUM];
    static const int start[] = {129, 153, 171, 195, 216};
    static const char *names[] = {"BOILER ACID", "BIT ANTENNA", "MOTOR PWM", "FIFTH WIRE", "POWER ZAP"};
    if (n != expected || n + 16 > 256 ||
        strcmp(syn_preset_name(0), historical ? "SQR BASS" : "ACID SAW") ||
        !*syn_legacy_name(SYN_FACTORY_V05_COUNT - 1) || *syn_legacy_name(SYN_FACTORY_V05_COUNT) ||
        *syn_preset_name(n) || syn_preset_color(n) != SYN_PRESET_COLOR_KEEP)
        return 1;
    if (historical) return 0;
    for (int i = 0; i < 5; ++i)
        if (strcmp(syn_preset_name(start[i]), names[i])) return 2;
    for (int i = SYN_FACTORY_V05_COUNT; i < n; ++i) {
        const char *name = syn_preset_name(i);
        int mono = syn_preset(i, candidate);
        if (!*name || strlen(name) > 13 || mono != (i < 171 || i >= 216)) return 3;
        for (int p = 0; p < SP_NUM; ++p) {
            const syn_param_t *spec = syn_param(p);
            if (candidate[p] < spec->min || candidate[p] > spec->max) {
                fprintf(stderr, "%s: %s=%d outside %d..%d\n", name, spec->name, candidate[p], spec->min, spec->max);
                return 4;
            }
        }
        for (int k = 0; k < i; ++k) {
            int othermono = syn_preset(k, other);
            if (!strcmp(syn_preset_name(k), name) || (mono == othermono && !memcmp(other, candidate, SP_NUM))) {
                fprintf(stderr, "%s duplicates %s\n", name, syn_preset_name(k)); return 5;
            }
        }
    }
    puts("240 sounds: expansion bank boundaries, range, mono/poly, IDs and distinct patch settings verified");
    return 0;
}
