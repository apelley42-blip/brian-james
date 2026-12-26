/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's reverb: ROOM and SPRING share one buffer (as Topo's fx.c does); PLATE has its own.
 * Only one model runs at a time, so they share the memory; switching models clears the buffer, so no tail carries over. */
#ifndef TOPO_REVERB_H
#define TOPO_REVERB_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_reverb_room.h"
#include "topo_reverb_spring.h"
#include "topo_reverb_plate.h"

#define TOPO_REVERB_SHARED_SAMPLES TOPO_ROOM_BUFFER_SAMPLES   /* 5934: ROOM's need, the largest */

/* NONE is only passed through while a model is being cleared, so the audio interrupt never runs a half-made one */
typedef enum { TOPO_REVERB_ROOM = 0, TOPO_REVERB_SPRING, TOPO_REVERB_PLATE, TOPO_REVERB_COUNT,
               TOPO_REVERB_NONE = TOPO_REVERB_COUNT } topo_reverb_model_t;

/* FREEZE holds the present sound as an endless wash, in the plate's tank: it takes in about a second and a half, then
 * shuts the door and stops losing. PLATE itself is busy meanwhile, so what you play goes through ROOM. */
typedef enum { TOPO_FREEZE_OFF, TOPO_FREEZE_IN, TOPO_FREEZE_HELD, TOPO_FREEZE_FADE } topo_freeze_t;

typedef struct {
    int16_t shared[TOPO_REVERB_SHARED_SAMPLES];
    volatile topo_reverb_model_t model;    /* the one running for what is played */
    topo_reverb_model_t want;              /* the one chosen */
    volatile topo_freeze_t frz;
    uint32_t frz_n;                        /* samples into this part of it */
    float frz_ms, frz_ref;                 /* the wash's loudness (squared), now and as it was caught */
    topo_reverb_plate_t plate;
    topo_reverb_room_t room;
    topo_reverb_spring_t spring;
} topo_reverb_t;

void topo_reverb_init(topo_reverb_t *r, topo_reverb_model_t model);
/* Switching clears the shared buffer and starts the new model from silence. */
void topo_reverb_set_model(topo_reverb_t *r, topo_reverb_model_t model);
/* one sample for the mix, whichever model runs: about -1..1 in, stereo out (ROOM and SPRING are mono) */
void topo_reverb_tick(topo_reverb_t *r, float in, float *l, float *rr);
void topo_reverb_freeze(topo_reverb_t *r, bool on);
/* the wash, stereo: 0 with FREEZE off */
void topo_reverb_freeze_tick(topo_reverb_t *r, float in, float *l, float *rr);
/* ROOM or SPRING only */
void topo_reverb_process(topo_reverb_t *r, const int32_t *in, int32_t *out, uint32_t n,
                         int32_t size, int32_t damp, int32_t level_q15, int freeze);

#endif
