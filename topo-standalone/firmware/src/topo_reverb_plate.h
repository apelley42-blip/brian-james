/* SPDX-License-Identifier: MPL-2.0
 * Ported from AMB-1 (app/dsp/amb.c, the plate): Copyright (C) 2026 Charles Vestal.
 * Dattorro's plate (J. Dattorro, "Effect Design, Part 1", JAES 1997): a predelay, four input diffusers, and a
 * figure-eight tank of two modulated halves. Single-precision float (the FM-1 has a single-precision FPU). */
#ifndef TOPO_REVERB_PLATE_H
#define TOPO_REVERB_PLATE_H

/* Size: the delay lines and taps as a percent of the paper's lengths (100 = Dattorro's full plate; 50 halves the
 * memory, the standalone's choice). Every line and tap scales together, so the tank keeps its proportions. */
#ifndef TOPO_PLATE_SIZE_PCT
#define TOPO_PLATE_SIZE_PCT 50
#endif
#define TOPO_PLATE_DS(n) ((((n) * 14818 + 5000) / 10000) * TOPO_PLATE_SIZE_PCT / 100)   /* 44100 / 29761 at 100% */
#define TOPO_PLATE_PRE 1323                              /* 30 ms predelay */
#define TOPO_PLATE_EXC TOPO_PLATE_DS(16)
#define TOPO_PLATE_BUFFER_FLOATS (TOPO_PLATE_PRE + TOPO_PLATE_DS(142) + TOPO_PLATE_DS(107) + TOPO_PLATE_DS(379) \
    + TOPO_PLATE_DS(277) + TOPO_PLATE_DS(672) + TOPO_PLATE_DS(4453) + TOPO_PLATE_DS(1800) + TOPO_PLATE_DS(3720) \
    + TOPO_PLATE_DS(908) + TOPO_PLATE_DS(4217) + TOPO_PLATE_DS(2656) + TOPO_PLATE_DS(3163) + 2 * (TOPO_PLATE_EXC + 2))

#define TOPO_PLATE_LINES 13

typedef struct {
    float *b;
    int n, i;
} topo_plate_line_t;

typedef struct {
    float buf[TOPO_PLATE_BUFFER_FLOATS];
    topo_plate_line_t dl[TOPO_PLATE_LINES];
    float bw, damp_l, damp_r, decay, decay_t, dd2, lfo_s, lfo_c;
    float damp_k;                    /* the tank's damping: 0.45, or 1 for none (a held wash) */
} topo_reverb_plate_t;

void topo_reverb_plate_init(topo_reverb_plate_t *p);
/* decay 0.5 .. 0.975 (the tank's feedback); the caller sets dd2 with it, as AMB-1 does (clamp(decay + 0.15, 0.25, 0.5)). */
void topo_reverb_plate_set_decay(topo_reverb_plate_t *p, float decay);
/* one sample: mono in, stereo out (added to *ol, *or_ as AMB-1 writes them) */
void topo_reverb_plate_tick(topo_reverb_plate_t *p, float in, float *ol, float *or_);

#endif
