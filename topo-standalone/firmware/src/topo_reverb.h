/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's reverb: one shared buffer for ROOM, SPRING and HALL (as Topo's fx.c shares ROOM's buffers).
 * Only one model runs at a time, so they share the memory; switching models clears the buffer, so no tail carries over. */
#ifndef TOPO_REVERB_H
#define TOPO_REVERB_H

#include <stdint.h>
#include "topo_reverb_room.h"
#include "topo_reverb_spring.h"

#define TOPO_REVERB_SHARED_SAMPLES TOPO_ROOM_BUFFER_SAMPLES   /* 5934: ROOM's need, the largest */

typedef enum { TOPO_REVERB_ROOM = 0, TOPO_REVERB_SPRING = 1 } topo_reverb_model_t;   /* HALL joins next */

typedef struct {
    int16_t shared[TOPO_REVERB_SHARED_SAMPLES];
    topo_reverb_model_t model;
    topo_reverb_room_t room;
    topo_reverb_spring_t spring;
} topo_reverb_t;

void topo_reverb_init(topo_reverb_t *r, topo_reverb_model_t model);
/* Switching clears the shared buffer and starts the new model from silence. */
void topo_reverb_set_model(topo_reverb_t *r, topo_reverb_model_t model);
void topo_reverb_process(topo_reverb_t *r, const int32_t *in, int32_t *out, uint32_t n,
                         int32_t size, int32_t damp, int32_t level_q15, int freeze);

#endif
