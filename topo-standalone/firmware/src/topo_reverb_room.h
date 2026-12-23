/* SPDX-License-Identifier: GPL-3.0-only
 * Ported from Topo (firmware/src/fx.c, ROOM): Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments.
 * Freeverb-style room: four damped combs and two allpasses, mono. */
#ifndef TOPO_REVERB_ROOM_H
#define TOPO_REVERB_ROOM_H

#include <stdint.h>

#define TOPO_ROOM_COMB_COUNT 4
#define TOPO_ROOM_AP_COUNT 2
#define TOPO_ROOM_BUFFER_SAMPLES (1116u + 1188u + 1277u + 1356u + 556u + 441u)

typedef struct {
    int16_t *buf;                        /* TOPO_ROOM_BUFFER_SAMPLES: the combs, then the allpasses (may be shared) */
    uint16_t comb_i[TOPO_ROOM_COMB_COUNT];
    uint16_t ap_i[TOPO_ROOM_AP_COUNT];
    int32_t comb_lp[TOPO_ROOM_COMB_COUNT];
} topo_reverb_room_t;

/* size and damp are Q15 (size ~0.76..0.99, damp 0..1 as in Topo's REV SIZE / REV DAMP). level is Q15
 * (Topo's send gain). freeze: 1 rings the room on, undamped, and takes no new input. Adds into out[0..n). */
void topo_reverb_room_init(topo_reverb_room_t *r, int16_t *buf);
void topo_reverb_room_process(topo_reverb_room_t *r, const int32_t *in, int32_t *out, uint32_t n,
                              int32_t size_q15, int32_t damp_q15, int32_t level_q15, int freeze);

#endif
