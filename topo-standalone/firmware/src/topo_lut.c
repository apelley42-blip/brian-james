/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_lut.h"
#include "fastmath.h"
#include "topo_lut_tables.h"   /* the tables, computed once with fm_sinf / fm_powf and kept in flash (read-only) */
#define SINE_N TOPO_LUT_SINE_N
#define POW2_N TOPO_LUT_POW2_N

void topo_lut_init(void) { }   /* nothing to fill: the tables are constant */

float topo_fsin(float phase) {
    float p = phase - fm_floorf(phase);
    float x = p * (float)SINE_N;
    uint32_t i = (uint32_t)x;
    float f = x - (float)i;
    return TOPO_LUT_SINE[i] + (TOPO_LUT_SINE[i + 1u] - TOPO_LUT_SINE[i]) * f;
}

float topo_cents_ratio(float cents) {
    /* 2^(cents/1200) = 2^(whole) * 2^(frac), frac from the table */
    float e = cents / 1200.0f;
    float w = fm_floorf(e);
    float x = (e - w) * (float)POW2_N;
    uint32_t i = (uint32_t)x;
    float f = x - (float)i;
    float frac = TOPO_LUT_POW2[i] + (TOPO_LUT_POW2[i + 1u] - TOPO_LUT_POW2[i]) * f;
    return frac * fm_powf(2.0f, (float)(int)w);   /* 2^w: exact for whole w */
}
