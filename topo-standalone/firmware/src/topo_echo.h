/* SPDX-License-Identifier: MPL-2.0
 * Ported from AMB-1 (app/dsp/amb.c, the echo: tape and Echoplex): Copyright (C) 2026 Charles Vestal.
 * An Echoplex (~160 ms, fed back, darker) and a tape loop (5.6 s at 11.025 kHz, 16-bit, mono), each repeat a little
 * darker and thinner. Two tape heads: the first plays the loop's length, the second a part of it.
 * Single-precision float, as AMB-1. The motion and LFO logic stays with the caller: it passes the head positions,
 * the pan gains, the feedback lean and the wow in each call. */
#ifndef TOPO_ECHO_H
#define TOPO_ECHO_H

#include <stdint.h>

#define TOPO_TAPE_N 13781           /* 1.25 s at 11.025 kHz (was 62000, 5.6 s: 124 KB of RAM; sized to fit the FM-1 RAM) */
#define TOPO_TAPE_SR 11025.0f
#define TOPO_PLEX_N 7100            /* 160 ms at 44.1 kHz */
#define TOPO_PLEX_TAP 2700          /* the right's tap: ~100 ms */

typedef struct {
    int16_t tape[TOPO_TAPE_N];
    int16_t plex[TOPO_PLEX_N];
    int tape_w, tape_ph, plex_w;
    float tape_acc, tape_lp, tape_hp, tape_p1, tape_p2, tape_c1, tape_c2;
    float plex_lp, plex_lp2;
    float echo_len, echo_len_t;   /* the loop's length in tape samples, and its target (glides) */
    float head2;                  /* the second head's place, as a part of the loop (0..1) */
    float fb;                     /* the feedback into the tape (AMB-1's echo_fb) */
} topo_echo_t;

void topo_echo_init(topo_echo_t *e);
/* the loop's length: seconds at the tape's rate (clamped to the tape). */
void topo_echo_set_length_secs(topo_echo_t *e, float secs);
void topo_echo_set_feedback(topo_echo_t *e, float fb);
void topo_echo_set_head2(topo_echo_t *e, float place);   /* 0..1 of the loop */
/* one sample: in (mono send). hg: pan gains for the heads, [0] head1 left, [1] head1 right, [2] head2 left,
 * [3] head2 right. lean: 0..1, how much of the feedback is the second head's. wow: a fraction of the length
 * (0.003 = AMB-1's full wow depth). Outputs: el, er (the tape), xl, xr (the Echoplex). */
void topo_echo_tick(topo_echo_t *e, float in, const float hg[4], float lean, float wow,
                    float *el, float *er, float *xl, float *xr);

#endif
