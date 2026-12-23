/* SPDX-License-Identifier: GPL-3.0-only
 * Ported from Topo (firmware/src/fx.c, rev_room): Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments. */
#include "topo_reverb_room.h"

static const uint16_t REV_COMB[TOPO_ROOM_COMB_COUNT] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[TOPO_ROOM_AP_COUNT] = {556, 441};

static int32_t clamp16(int32_t v) {
    return v < -32768 ? -32768 : (v > 32767 ? 32767 : v);
}

static int32_t mulq15(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * b) >> 15);
}

void topo_reverb_room_init(topo_reverb_room_t *r, int16_t *buf) {
    r->buf = buf;
    for (uint32_t i = 0; i < TOPO_ROOM_BUFFER_SAMPLES; ++i)
        buf[i] = 0;
    for (int k = 0; k < TOPO_ROOM_COMB_COUNT; ++k) {
        r->comb_i[k] = 0;
        r->comb_lp[k] = 0;
    }
    for (int k = 0; k < TOPO_ROOM_AP_COUNT; ++k)
        r->ap_i[k] = 0;
}

void topo_reverb_room_process(topo_reverb_room_t *r, const int32_t *in, int32_t *out, uint32_t n,
                              int32_t size_q15, int32_t damp_q15, int32_t level_q15, int freeze) {
    /* Freeze: rings on, undamped, takes no new input (as Topo's REV FREEZE). */
    int32_t size = size_q15;
    int32_t damp = damp_q15;
    int32_t ig = level_q15;
    if (freeze) {
        size += mulq15(32700 - size, 32767);
        damp += mulq15(32767 - damp, 32767);
        ig = 0;
    }
    int32_t damp_k = 32767 - damp;

    for (uint32_t i = 0; i < n; ++i) {
        int32_t a = 0;
        int16_t *c = r->buf;
        int32_t x = mulq15(in[i], ig);
        for (int k = 0; k < TOPO_ROOM_COMB_COUNT; ++k) {
            int32_t o = c[r->comb_i[k]];
            r->comb_lp[k] = o + mulq15(r->comb_lp[k] - o, damp_k);
            c[r->comb_i[k]] = (int16_t)clamp16(x + mulq15(r->comb_lp[k], size));
            if (++r->comb_i[k] >= REV_COMB[k])
                r->comb_i[k] = 0;
            a += o;
            c += REV_COMB[k];
        }
        c = r->buf + (1116u + 1188u + 1277u + 1356u);
        for (int k = 0; k < TOPO_ROOM_AP_COUNT; ++k) {
            int32_t o = c[r->ap_i[k]];
            int32_t v = a + (o >> 1);
            c[r->ap_i[k]] = (int16_t)clamp16(v);
            a = o - a;                      /* Freeverb: out = buf - in */
            if (++r->ap_i[k] >= REV_AP[k])
                r->ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a;
    }
}
