/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Public UI description of an integer knob. Its number and range are the
 * existing settings interface; it contains no audio processing. */
typedef struct {
    const char *name;
    uint8_t max, def;
    const char *const *names;
} bong_param_t;
