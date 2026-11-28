/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include <assert.h>
#include <stdio.h>

static void settle(void)
{
    // A shed release is audible for ~10 ms. Process well beyond that so
    // syn_voices() reports the retained allocation, not its fading tails.
    for (int i = 0; i < 64; ++i) {
        float l[SYN_CTL], r[SYN_CTL], rv[SYN_CTL], dl[SYN_CTL];
        syn_prepare();
        syn_half(0); syn_half(1);
        syn_mix(l, r, rv, dl);
    }
}

int main(void)
{
    // A bass note started first, then 16 independent poly note-ons.
    syn_init();
    syn_set(1, SP_VOICES, 1);
    syn_note_on(1, 38, .85f, -1, 1);
    for (int i = 0; i < 8; ++i) {
        syn_note_on(2, 55 + i, .8f, -1, 0);
        syn_note_on(3, 68 + i, .8f, -1, 0);
    }
    settle();
    if (syn_voices(1) != 1) {
        fputs("poly note-on stole the earlier mono bass\n", stderr);
        return 1;
    }
    assert(syn_pitch16(1) == 38 * 16 && syn_voices(-1) == 16);

    // An idle mono track takes no permanent reservation: use all 16 poly
    // slots across the other tracks, then play it and displace a poly note.
    syn_init();
    syn_set(1, SP_VOICES, 1);
    for (int i = 0; i < 8; ++i) {
        syn_note_on(2, 55 + i, .8f, -1, 0);
        syn_note_on(3, 68 + i, .8f, -1, 0);
    }
    assert(syn_voices(2) == 8 && syn_voices(3) == 8);
    syn_note_on(1, 40, .85f, -1, 1);
    settle();
    assert(syn_voices(1) == 1 && syn_voices(2) == 7 && syn_voices(3) == 8);

    // Lower the normal governor cap; poly notes lose before mono. Lower
    // again to the emergency floor; retain one note per mono track before
    // the extra unison voices, so neither line suddenly goes away.
    syn_init();
    syn_set(1, SP_VOICES, 4);
    syn_set(2, SP_VOICES, 4);
    syn_note_on(1, 38, .85f, -1, 1);
    syn_note_on(2, 50, .85f, -1, 1);
    for (int i = 0; i < 8; ++i) syn_note_on(3, 65 + i, .8f, -1, 0);
    syn_pool(8);
    settle();
    assert(syn_voices(1) == 4 && syn_voices(2) == 4 && !syn_voices(3));
    syn_pool(3);
    settle();
    assert(syn_voices(-1) == 3 && syn_voices(1) >= 1 && syn_voices(2) >= 1);
    syn_note_on(3, 91, .85f, -1, 0);
    settle();
    assert(syn_voices(-1) == 3 && !syn_voices(3));
    syn_pool(16);
    syn_note_on(3, 91, .85f, -1, 0);
    settle();
    assert(syn_voices(-1) == 4 && syn_pitch16(3) == 91 * 16);

    // Within the poly rank a release gives way before a held note,
    // even when the released note was struck later.
    syn_init();
    syn_pool(2);
    syn_set(1, SP_VOICES, 1);
    syn_set(3, SP_AR, 127);
    syn_note_on(2, 60, .85f, -1, 0);
    syn_note_on(3, 65, .85f, -1, 0);
    settle();
    syn_note_off(3, 65);
    syn_note_on(1, 37, .85f, -1, 1);
    settle();
    assert(syn_voices(2) == 1 && !syn_voices(3));

    // When a part changes its voice mode, even a same-pitch POLY event
    // cannot take the MONO slot instantly. Wait for explicit release/cut.
    syn_init();
    syn_pool(1);
    syn_set(1, SP_VOICES, 1);
    syn_note_on(1, 38, .85f, -1, 1);
    syn_note_on_f(1, 44, .85f, -1, 0, SN_SLIDE);
    syn_note_on(1, 38, .85f, -1, 0);
    settle();
    assert(syn_pitch16(1) == 38 * 16);
    syn_note_on(2, 65, .85f, -1, 0);
    settle();
    assert(!syn_voices(2) && syn_voices(-1) == 1);

    // A choked slot is not resurrected by same-note retrigger or slide when
    // it would exceed cap. The lead remains available for mono legato.
    syn_init();
    syn_set(1, SP_VOICES, 1);
    syn_note_on(1, 38, .85f, -1, 1);
    syn_note_on(2, 65, .8f, -1, 0);
    syn_pool(1);
    syn_note_on_f(2, 65, .8f, -1, 0, SN_SLIDE);
    syn_note_on_f(1, 42, .85f, -1, 1, SN_SLIDE);
    settle();
    assert(syn_voices(-1) == 1 && syn_voices(1) == 1 && !syn_voices(2));
    assert(syn_pitch16(1) > 38 * 16);
    puts("PASS: mono reservation, poly pool reuse, initial and emergency cap, slide/retrigger under pressure");
    return 0;
}
