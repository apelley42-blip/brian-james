/* SPDX-License-Identifier: GPL-3.0-only
 * The shared-buffer selector for the standalone's reverb models (see topo_reverb.h). */
#include "topo_reverb.h"

#define PLATE_DECAY 0.86f            /* long and soft */
#define PLATE_IN 0.58f               /* these two sit PLATE and SPRING beside ROOM in loudness */
#define SPRING_OUT 2.2f

static void clear_shared(topo_reverb_t *r) {
    for (uint32_t i = 0; i < TOPO_REVERB_SHARED_SAMPLES; ++i)
        r->shared[i] = 0;
}

static void start_model(topo_reverb_t *r, topo_reverb_model_t model) {
    r->model = TOPO_REVERB_NONE;
    if (model == TOPO_REVERB_PLATE) {
        topo_reverb_plate_init(&r->plate);
        r->plate.decay = PLATE_DECAY;
        topo_reverb_plate_set_decay(&r->plate, PLATE_DECAY);
    } else {
        clear_shared(r);
        if (model == TOPO_REVERB_ROOM)
            topo_reverb_room_init(&r->room, r->shared);
        else
            topo_reverb_spring_init(&r->spring, r->shared);
    }
    __asm__ volatile("" ::: "memory");      /* everything above is written before the model is let run */
    r->model = model;
}

void topo_reverb_init(topo_reverb_t *r, topo_reverb_model_t model) {
    start_model(r, model);
}

void topo_reverb_set_model(topo_reverb_t *r, topo_reverb_model_t model) {
    if (model == r->model || model >= TOPO_REVERB_COUNT)
        return;
    start_model(r, model);
}

void topo_reverb_tick(topo_reverb_t *r, float in, float *l, float *rr) {
    *l = *rr = 0.0f;
    if (r->model == TOPO_REVERB_PLATE) {
        topo_reverb_plate_tick(&r->plate, in * PLATE_IN, l, rr);
    } else if (r->model != TOPO_REVERB_NONE) {
        int32_t i = (int32_t)(in * 8000.0f), o = 0;
        topo_reverb_process(r, &i, &o, 1, 64, 64, 2580, 0);
        *l = *rr = (float)o * (r->model == TOPO_REVERB_SPRING ? SPRING_OUT / 8000.0f : 1.0f / 8000.0f);
    }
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
