/* SPDX-License-Identifier: MPL-2.0
 * Ported from AMB-1 (app/dsp/amb.c, the echo: tape and Echoplex): Copyright (C) 2026 Charles Vestal. */
#include "topo_echo.h"

static float tape_read(const topo_echo_t *e, float d) {          /* d quarter-rate samples ago */
    int k = (int)d, i0, i1;
    float f = d - (float)k, a, c;
    i0 = e->tape_w - k;
    i1 = i0 - 1;
    if (i0 < 0) i0 += TOPO_TAPE_N;
    if (i1 < 0) i1 += TOPO_TAPE_N;
    a = (float)e->tape[i0];
    c = (float)e->tape[i1];
    return (a + (c - a) * f) * (1.0f / 12000.0f);
}

static int16_t s16(float x) {
    x *= 12000.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : (x < -32767.0f ? -32767.0f : x));
}

void topo_echo_init(topo_echo_t *e) {
    for (int i = 0; i < TOPO_TAPE_N; ++i) e->tape[i] = 0;
    for (int i = 0; i < TOPO_PLEX_N; ++i) e->plex[i] = 0;
    e->tape_w = 0; e->tape_ph = 0; e->plex_w = 0;
    e->tape_acc = e->tape_lp = e->tape_hp = e->tape_p1 = e->tape_p2 = e->tape_c1 = e->tape_c2 = 0.0f;
    e->plex_lp = e->plex_lp2 = 0.0f;
    e->echo_len = 0.0f;
    e->echo_len_t = 0.75f * TOPO_TAPE_SR;   /* a default of three quarters of a second until set */
    e->head2 = 0.75f;
    e->fb = 0.0f;
}

void topo_echo_set_length_secs(topo_echo_t *e, float secs) {
    float t = secs * TOPO_TAPE_SR;
    if (t > (float)(TOPO_TAPE_N - 8)) t = (float)(TOPO_TAPE_N - 8);
    if (t < 1.0f) t = 1.0f;
    e->echo_len_t = t;
    if (e->echo_len <= 0.0f) e->echo_len = t;
}

void topo_echo_set_feedback(topo_echo_t *e, float fb) { e->fb = fb; }

void topo_echo_set_head2(topo_echo_t *e, float place) {
    e->head2 = place < 0.0f ? 0.0f : (place > 1.0f ? 1.0f : place);
}

void topo_echo_tick(topo_echo_t *e, float in, const float hg[4], float lean, float wow,
                    float *el, float *er, float *xl, float *xr) {
    float y = (float)e->plex[e->plex_w] * (1.0f / 12000.0f);          /* the Echoplex: 160 ms, fed back, darker */
    int t = e->plex_w - TOPO_PLEX_TAP;
    e->plex_lp += 0.35f * (y - e->plex_lp);
    e->plex_lp2 += 0.35f * ((float)e->plex[t < 0 ? t + TOPO_PLEX_N : t] * (1.0f / 12000.0f) - e->plex_lp2);
    e->plex[e->plex_w] = s16(in + 0.55f * e->plex_lp);
    if (++e->plex_w >= TOPO_PLEX_N) e->plex_w = 0;
    *xl = e->plex_lp;
    *xr = e->plex_lp2;

    e->tape_acc += in + 0.3f * e->plex_lp;
    if (++e->tape_ph >= 4) {                                           /* the tape, a quarter of the time */
        float d, h1, h2, fb;
        e->tape_ph = 0;
        e->echo_len += (e->echo_len_t - e->echo_len) * 0.001f;
        d = e->echo_len * (1.0f + wow);
        if (d > (float)(TOPO_TAPE_N - 4)) d = (float)(TOPO_TAPE_N - 4);
        h1 = tape_read(e, d);
        h2 = tape_read(e, d * e->head2);
        e->tape_lp += 0.55f * (h1 + lean * (h2 - h1) - e->tape_lp);     /* each time round: darker, thinner */
        e->tape_hp += 0.03f * (e->tape_lp - e->tape_hp);
        fb = e->tape_lp - e->tape_hp;
        if (++e->tape_w >= TOPO_TAPE_N) e->tape_w = 0;
        e->tape[e->tape_w] = s16(e->tape_acc * 0.25f + e->fb * fb);
        e->tape_acc = 0.0f;
        e->tape_p1 = e->tape_c1;
        e->tape_p2 = e->tape_c2;
        e->tape_c1 = h1;
        e->tape_c2 = h2;
    }
    {   /* between the tape's samples: a line from the last to the next; then to the field */
        float f = (float)e->tape_ph * 0.25f;
        float h1 = e->tape_p1 + (e->tape_c1 - e->tape_p1) * f, h2 = e->tape_p2 + (e->tape_c2 - e->tape_p2) * f;
        *el = hg[0] * h1 + hg[2] * h2;
        *er = hg[1] * h1 + hg[3] * h2;
    }
}
