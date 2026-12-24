/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_lut.h"
#include "fastmath.h"

#define SINE_N 1024
#define POW2_N 256

static float sine_tab[SINE_N + 1];
static float pow2_tab[POW2_N + 1];
static int lut_ready = 0;

void topo_lut_init(void) {
    for (uint32_t i = 0; i <= SINE_N; ++i)
        sine_tab[i] = fm_sinf(6.2831853f * (float)i / (float)SINE_N);
    for (uint32_t i = 0; i <= POW2_N; ++i)
        pow2_tab[i] = fm_powf(2.0f, (float)i / (float)POW2_N);
    lut_ready = 1;
}

float topo_fsin(float phase) {
    float p = phase - fm_floorf(phase);
    float x = p * (float)SINE_N;
    uint32_t i = (uint32_t)x;
    float f = x - (float)i;
    return sine_tab[i] + (sine_tab[i + 1u] - sine_tab[i]) * f;
}

float topo_cents_ratio(float cents) {
    /* 2^(cents/1200) = 2^(whole) * 2^(frac), frac from the table */
    float e = cents / 1200.0f;
    float w = fm_floorf(e);
    float x = (e - w) * (float)POW2_N;
    uint32_t i = (uint32_t)x;
    float f = x - (float)i;
    float frac = pow2_tab[i] + (pow2_tab[i + 1u] - pow2_tab[i]) * f;
    return frac * fm_powf(2.0f, (float)(int)w);   /* 2^w: exact for whole w */
}
