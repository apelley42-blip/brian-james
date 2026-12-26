/* SPDX-License-Identifier: MPL-2.0
 * Ported from AMB-1 (app/dsp/amb.c, the plate): Copyright (C) 2026 Charles Vestal. */
#include "topo_reverb_plate.h"

enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
#define DS TOPO_PLATE_DS
#define EXC TOPO_PLATE_EXC
static const int DL_LEN[L_N] = {TOPO_PLATE_PRE, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};

static float tap(const topo_plate_line_t *d, int k) {
    int j = d->i - k;
    return d->b[j < 0 ? j + d->n : j];
}

static void push(topo_plate_line_t *d, float x) {
    d->b[d->i] = x;
    if (++d->i >= d->n)
        d->i = 0;
}

/* flush denormals to zero, as AMB-1's fm_flush does (a feedback tail must not sit in denormal range) */
static float flush(float x) {
    return (x < 1e-20f && x > -1e-20f) ? 0.0f : x;
}

static float allpass(topo_plate_line_t *d, int len, float x, float g) {
    float z = tap(d, len), v = x - g * z;
    push(d, flush(v));
    return z + g * v;
}

static float allpass_mod(topo_plate_line_t *d, float len, float x, float g) {
    int k = (int)len;
    float f = len - (float)k, z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f, v = x - g * z;
    push(d, flush(v));
    return z + g * v;
}

void topo_reverb_plate_init(topo_reverb_plate_t *p) {
    float *q = p->buf;
    for (int k = 0; k < L_N; ++k) {
        p->dl[k].b = q;
        p->dl[k].n = DL_LEN[k];
        p->dl[k].i = 0;
        q += DL_LEN[k];
    }
    for (int i = 0; i < TOPO_PLATE_BUFFER_FLOATS; ++i)
        p->buf[i] = 0.0f;
    p->bw = p->damp_l = p->damp_r = 0.0f;
    p->decay = p->decay_t = 0.5f;
    p->dd2 = 0.5f;
    p->lfo_s = 0.0f;
    p->lfo_c = 1.0f;
    p->damp_k = 0.45f;
}

void topo_reverb_plate_set_decay(topo_reverb_plate_t *p, float decay) {
    p->decay_t = decay;
    p->decay += (decay - p->decay) * 0.002f;
    float dd2 = p->decay + 0.15f;
    p->dd2 = dd2 < 0.25f ? 0.25f : (dd2 > 0.5f ? 0.5f : dd2);
}

void topo_reverb_plate_tick(topo_reverb_plate_t *p, float in, float *ol, float *or_) {
    float x, a, b;
    float fb_l = tap(&p->dl[L_D2R], DS(3163)), fb_r = tap(&p->dl[L_D2L], DS(3720));
    push(&p->dl[L_PRE], in);
    x = tap(&p->dl[L_PRE], TOPO_PLATE_PRE);
    p->bw += 0.6f * (x - p->bw);
    x = allpass(&p->dl[L_IN1], DS(142), p->bw, 0.75f);
    x = allpass(&p->dl[L_IN2], DS(107), x, 0.75f);
    x = allpass(&p->dl[L_IN3], DS(379), x, 0.625f);
    x = allpass(&p->dl[L_IN4], DS(277), x, 0.625f);
    {
        float s = p->lfo_s + 0.0001f * p->lfo_c, c = p->lfo_c - 0.0001f * s;
        p->lfo_s = s;
        p->lfo_c = c;
    }
    a = allpass_mod(&p->dl[L_APL], (float)DS(672) + (float)EXC * p->lfo_s, x + p->decay * fb_l, -0.7f);
    push(&p->dl[L_D1L], a);
    b = tap(&p->dl[L_D1L], DS(4453));
    p->damp_l += p->damp_k * (b - p->damp_l);
    b = allpass(&p->dl[L_AP2L], DS(1800), p->damp_l * p->decay, p->dd2);
    push(&p->dl[L_D2L], b);
    a = allpass_mod(&p->dl[L_APR], (float)DS(908) + (float)EXC * p->lfo_c, x + p->decay * fb_r, -0.7f);
    push(&p->dl[L_D1R], a);
    b = tap(&p->dl[L_D1R], DS(4217));
    p->damp_r += p->damp_k * (b - p->damp_r);
    b = allpass(&p->dl[L_AP2R], DS(2656), p->damp_r * p->decay, p->dd2);
    push(&p->dl[L_D2R], b);
    *ol = 0.6f * (tap(&p->dl[L_D1R], DS(266)) + tap(&p->dl[L_D1R], DS(2974)) - tap(&p->dl[L_AP2R], DS(1913)) +
                  tap(&p->dl[L_D2R], DS(1996)) - tap(&p->dl[L_D1L], DS(1990)) - tap(&p->dl[L_AP2L], DS(187)) -
                  tap(&p->dl[L_D2L], DS(1066)));
    *or_ = 0.6f * (tap(&p->dl[L_D1L], DS(353)) + tap(&p->dl[L_D1L], DS(3627)) - tap(&p->dl[L_AP2L], DS(1228)) +
                   tap(&p->dl[L_D2L], DS(2673)) - tap(&p->dl[L_D1R], DS(2111)) - tap(&p->dl[L_AP2R], DS(335)) -
                   tap(&p->dl[L_D2R], DS(121)));
}
