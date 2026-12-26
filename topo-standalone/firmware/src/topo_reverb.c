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

static void start_plate(topo_reverb_t *r) {
    topo_reverb_plate_init(&r->plate);
    r->plate.decay = PLATE_DECAY;
    topo_reverb_plate_set_decay(&r->plate, PLATE_DECAY);
}

static void start_model(topo_reverb_t *r, topo_reverb_model_t model) {
    r->model = TOPO_REVERB_NONE;
    if (model == TOPO_REVERB_PLATE) {
        r->frz = TOPO_FREEZE_OFF;
        start_plate(r);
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
    r->frz = TOPO_FREEZE_OFF;
    r->want = model;
    start_model(r, model);
}

void topo_reverb_set_model(topo_reverb_t *r, topo_reverb_model_t model) {
    if (model >= TOPO_REVERB_COUNT)
        return;
    r->want = model;
    if (model == TOPO_REVERB_PLATE && (r->frz == TOPO_FREEZE_IN || r->frz == TOPO_FREEZE_HELD))
        model = TOPO_REVERB_ROOM;
    if (model != r->model)
        start_model(r, model);
}

#define FREEZE_IN_N 66150u           /* 1.5 s */
#define FREEZE_FADE_N 352800u        /* 8 s: the plate has died away */

void topo_reverb_freeze(topo_reverb_t *r, bool on) {
    bool is = r->frz == TOPO_FREEZE_IN || r->frz == TOPO_FREEZE_HELD;
    if (on == is)
        return;
    if (on) {
        if (r->model == TOPO_REVERB_PLATE)
            start_model(r, TOPO_REVERB_ROOM);              /* its tail stays in the tank and is held too */
        else if (r->frz == TOPO_FREEZE_OFF)
            start_plate(r);
        r->frz_n = 0u;
        r->frz_ms = 0.0f;
        __asm__ volatile("" ::: "memory");
        r->frz = TOPO_FREEZE_IN;
    } else {
        r->frz = TOPO_FREEZE_FADE;
        r->frz_n = 0u;
        r->plate.damp_k = 0.45f;
        r->plate.decay = PLATE_DECAY;
        if (r->want == TOPO_REVERB_PLATE) {                /* the plate goes back to work, the wash dying in it */
            __asm__ volatile("" ::: "memory");
            r->frz = TOPO_FREEZE_OFF;
            r->model = TOPO_REVERB_PLATE;
        }
    }
}

void topo_reverb_freeze_tick(topo_reverb_t *r, float in, float *l, float *rr) {
    topo_reverb_plate_t *p = &r->plate;
    *l = *rr = 0.0f;
    if (r->frz == TOPO_FREEZE_OFF)
        return;
    if (r->frz == TOPO_FREEZE_IN) {
        /* in: opens and shuts over 50 ms, and holds what it has while it listens */
        float g = (float)(r->frz_n < FREEZE_IN_N / 2u ? r->frz_n : FREEZE_IN_N - r->frz_n) * (1.0f / 2205.0f);
        p->decay = 0.96f;
        topo_reverb_plate_tick(p, in * PLATE_IN * (g > 1.0f ? 1.0f : g), l, rr);
        r->frz_ms += (*l * *l + *rr * *rr - r->frz_ms) * 0.00005f;
        if (++r->frz_n >= FREEZE_IN_N) {
            r->frz_n = 0u;
            r->frz_ref = r->frz_ms;
            p->damp_k = 1.0f;
            p->decay = 1.0f;
            r->frz = TOPO_FREEZE_HELD;
        }
        return;
    }
    topo_reverb_plate_tick(p, 0.0f, l, rr);
    r->frz_n++;
    if (r->frz == TOPO_FREEZE_FADE) {
        if (r->frz_n >= FREEZE_FADE_N)
            r->frz = TOPO_FREEZE_OFF;
        return;
    }
    /* the tank's moving lines lose a little each time round: put back just that, so the wash keeps its loudness */
    r->frz_ms += (*l * *l + *rr * *rr - r->frz_ms) * 0.00001f;
    if ((r->frz_n & 1023u) == 0u && r->frz_ref > 1e-9f) {
        float d = 1.0f + 0.01f * (1.0f - r->frz_ms / r->frz_ref);
        p->decay = d < 0.99f ? 0.99f : (d > 1.004f ? 1.004f : d);
    }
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
