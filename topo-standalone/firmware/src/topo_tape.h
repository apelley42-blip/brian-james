/* SPDX-License-Identifier: GPL-3.0-only
 * The last stage: everything (pad, lead, room and echo) through one worn tape, then a layer of hiss and crackle.
 * Tape: one moving delay for wow, flutter and drift, light saturation and duller highs, all on one amount. At 0 it
 * passes the sound through untouched. Dust: hiss and crackle on their own level; 0 is silent. */
#ifndef TOPO_TAPE_H
#define TOPO_TAPE_H

#include <stdint.h>

#define TOPO_TAPE_LINE 512u          /* the moving delay, 11.6 ms a side: a power of two */

typedef struct {
    float line[2][TOPO_TAPE_LINE];
    uint32_t w;
    float sr;
    float amount, amount_t;          /* 0..1, and its target */
    float dust, dust_t;
    float wow, flut;                 /* phases, 0..1 */
    float drift, drift_t;            /* a slow random wander, -1..1 */
    uint32_t drift_n;
    float lp[2];
    float crack[2];                  /* the crackle's bursts, dying away */
    uint32_t rng;
} topo_tape_t;

void topo_tape_init(topo_tape_t *t, float sr);
void topo_tape_set_amount(topo_tape_t *t, float amount);
void topo_tape_set_dust(topo_tape_t *t, float dust);
void topo_tape_process(topo_tape_t *t, float *l, float *r);

#endif
