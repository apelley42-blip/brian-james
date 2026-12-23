/* SPDX-License-Identifier: GPL-3.0-only
 * The shared-buffer selector for the standalone's reverb models (see topo_reverb.h). */
#include "topo_reverb.h"

static void clear_shared(topo_reverb_t *r) {
    for (uint32_t i = 0; i < TOPO_REVERB_SHARED_SAMPLES; ++i)
        r->shared[i] = 0;
}

static void start_model(topo_reverb_t *r) {
    clear_shared(r);
    if (r->model == TOPO_REVERB_ROOM)
        topo_reverb_room_init(&r->room, r->shared);
    else
        topo_reverb_spring_init(&r->spring, r->shared);
}

void topo_reverb_init(topo_reverb_t *r, topo_reverb_model_t model) {
    r->model = model;
    start_model(r);
}

void topo_reverb_set_model(topo_reverb_t *r, topo_reverb_model_t model) {
    if (model == r->model)
        return;
    r->model = model;
    start_model(r);
}

void topo_reverb_process(topo_reverb_t *r, const int32_t *in, int32_t *out, uint32_t n,
                         int32_t size, int32_t damp, int32_t level_q15, int freeze) {
    if (r->model == TOPO_REVERB_ROOM) {
        /* ROOM's SIZE and DAMP are Q15 (Topo's REV SIZE/DAMP scaled to the room's range). */
        int32_t room_size = 25000 + size * 50;
        int32_t room_damp = 32767 - damp * 200;
        topo_reverb_room_process(&r->room, in, out, n, room_size, room_damp, level_q15, freeze);
    } else {
        topo_reverb_spring_process(&r->spring, r->shared, in, out, n, size, damp, level_q15, freeze);
    }
}
