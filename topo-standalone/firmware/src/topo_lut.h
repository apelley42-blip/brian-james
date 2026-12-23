/* SPDX-License-Identifier: GPL-3.0-only
 * Lookup tables for the per-sample maths, so the FM-1 does not call sinf/powf in the audio block. */
#ifndef TOPO_LUT_H
#define TOPO_LUT_H

#include <stdint.h>

/* sin(2*pi*phase) for phase in turns (any float; the fraction is used). Linear interpolation in a 1024-entry table. */
float topo_fsin(float phase);
/* 2^(cents/1200): the pitch ratio for a detune in cents, from a 256-entry table of 2^frac. */
float topo_cents_ratio(float cents);
/* Builds the tables. Call once at start (host and device). */
void topo_lut_init(void);

#endif
