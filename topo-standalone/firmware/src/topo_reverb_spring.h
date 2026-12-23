/* SPDX-License-Identifier: GPL-3.0-only
 * Ported from Topo (firmware/src/fx.c, rev_spring): Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments.
 * One spring of a spring tank: a low cut, 10 stretched allpasses (chirp, boing), a loop line, a damped decay.
 * Its loop line is passed in, so it can share ROOM's buffer as Topo does. */
#ifndef TOPO_REVERB_SPRING_H
#define TOPO_REVERB_SPRING_H

#include <stdint.h>

#define TOPO_SPRING_LOOP_SAMPLES 4096u   /* the loop's line: a power of two */
#define TOPO_SPRING_AP_STAGES 10u

typedef struct {
    uint16_t sp_w;                       /* the loop's write index */
    int32_t sp_lp, sp_hp, sp_he, sp_size;
    uint32_t sp_ph;                      /* the output tap's wobble phase */
    int32_t ap[4 * (TOPO_SPRING_AP_STAGES + 1)];   /* stage states, 4 sub-chains */
} topo_reverb_spring_t;

/* loop: caller's buffer of TOPO_SPRING_LOOP_SAMPLES int16 (may be shared with ROOM).
 * size: SIZE, 0 .. 127 (sets the loop's length and gain). damp: DAMP, 0 .. 127 (the loop's low-pass).
 * level_q15: the input gain. freeze: 1 rings the loop on with no new input. Adds into out[0..n). */
void topo_reverb_spring_init(topo_reverb_spring_t *s, int16_t *loop);
void topo_reverb_spring_process(topo_reverb_spring_t *s, int16_t *loop, const int32_t *in, int32_t *out, uint32_t n,
                                int32_t size, int32_t damp, int32_t level_q15, int freeze);

#endif
