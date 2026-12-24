/* SPDX-License-Identifier: GPL-3.0-only
 * Ported from Topo (firmware/src/fx.c, rev_spring): Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments. */
#include "topo_reverb_spring.h"
#include "fastmath.h"

#define SP_MASK (TOPO_SPRING_LOOP_SAMPLES - 1u)
#define SP_N TOPO_SPRING_AP_STAGES
#define SP_A 2867                        /* allpass coefficient, Q12 (0.7) */

static int32_t clamp16(int32_t v) { return v < -32768 ? -32768 : (v > 32767 ? 32767 : v); }
static int32_t mulq15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }

void topo_reverb_spring_init(topo_reverb_spring_t *s, int16_t *loop) {
    for (uint32_t i = 0; i < TOPO_SPRING_LOOP_SAMPLES; ++i) loop[i] = 0;
    for (uint32_t i = 0; i < 4u * (SP_N + 1u); ++i) s->ap[i] = 0;
    s->sp_w = 0; s->sp_lp = 0; s->sp_hp = 0; s->sp_he = 0; s->sp_size = 0; s->sp_ph = 0;
}

void topo_reverb_spring_process(topo_reverb_spring_t *s, int16_t *ln, const int32_t *in, int32_t *out, uint32_t n,
                                int32_t size, int32_t damp, int32_t level_q15, int freeze) {
    if (size < 0) size = 0;
    if (size > 127) size = 127;
    if (damp < 0) damp = 0;
    if (damp > 127) damp = 127;
    int32_t g = 19661 + size * 85;                  /* the loop's gain, 0.6 .. 0.93 (Q15) */
    int32_t kl = 26000 - damp * 160;                /* the loop's low-pass: ~9 kHz .. ~1.3 kHz (Q15) */
    int32_t ig = level_q15;
    int32_t len = (int32_t)(1323u + ((uint32_t)size * 1323u >> 7)) << 8;   /* 30 .. 60 ms at 44.1 kHz, Q8 */
    if (freeze) {
        g += mulq15(32700 - g, 32767);
        kl += mulq15(32767 - kl, 32767);
        ig = 0;
    }
    if (!s->sp_size)
        s->sp_size = len;
    {
        int32_t d = len - s->sp_size;
        s->sp_size += d < -256 ? -256 : (d > 256 ? 256 : d);   /* SIZE glides, a step a sample at most */
    }
    int32_t L = s->sp_size >> 8;
    s->sp_ph += 2u * 551133u;                        /* the wobble: 2 * LFO_INC[24], as Topo's fx.c */
    float phase = (float)s->sp_ph * 6.2831853f / 4294967296.0f;
    int32_t w = (s->sp_size >> 1) + (int32_t)(fm_sinf(phase) * 384.0f);   /* the far end, Q8, 1.5 samples deep */
    int32_t L2 = w >> 8, f = w & 255, L3 = (L * 3) >> 2;
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t wp = s->sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(in[i], ig), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        s->sp_lp += mulq15(r - s->sp_lp, kl);
        o = s->sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;
        o = x - s->sp_hp + s->sp_he;
        s->sp_he = o & 63;
        s->sp_hp += o >> 6;
        x -= s->sp_hp;
        p = s->ap[j];
        s->ap[j] = x;
        for (uint32_t k = 1; k <= SP_N; ++k) {
            int32_t v = (x - s->ap[j + k]) * SP_A;
            o = s->ap[j + k];
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            s->ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp16(x);
        s->sp_w = (uint16_t)(wp + 1u);
        out[i] += (t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2;
    }
}
