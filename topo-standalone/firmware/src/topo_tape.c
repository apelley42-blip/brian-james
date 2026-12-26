/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_tape.h"
#include "topo_lut.h"
#include "fastmath.h"

#define MASK (TOPO_TAPE_LINE - 1u)
#define BASE_DELAY 2.0f              /* samples: a whole number, so amount 0 is exact */
#define WOW_HZ 0.55f
#define WOW_DEPTH 100.0f             /* samples: about 14 cents each way at full */
#define FLUT_HZ 6.3f
#define FLUT_DEPTH 3.0f              /* about 5 cents */
#define DRIFT_DEPTH 90.0f

static float rnd(uint32_t *s) {      /* -1..1 */
    *s = *s * 1664525u + 1013904223u;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}

void topo_tape_init(topo_tape_t *t, float sr) {
    topo_lut_init();
    { uint8_t *z = (uint8_t *)t; for (uint32_t i = 0; i < sizeof *t; i++) z[i] = 0; }
    t->sr = sr;
    t->rng = 0x7A9E1971u;
}

static float unit(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
void topo_tape_set_amount(topo_tape_t *t, float amount) { t->amount_t = unit(amount); }
void topo_tape_set_dust(topo_tape_t *t, float dust) { t->dust_t = unit(dust); }

/* the line d samples ago, on a four-point curve */
static float tap(const float *line, uint32_t w, float d) {
    uint32_t i = (uint32_t)d;
    float f = d - (float)i;
    float a = line[(w - i + 1u) & MASK], b = line[(w - i) & MASK];
    float c = line[(w - i - 1u) & MASK], e = line[(w - i - 2u) & MASK];
    float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
}

void topo_tape_process(topo_tape_t *t, float *l, float *r) {
    const float inv = 1.0f / t->sr;
    float *io[2] = {l, r};
    /* the knob glides: a jump in the delay would click */
    t->amount += (t->amount_t - t->amount) * 6.0f * inv;
    if (t->amount_t == 0.0f && t->amount < 1e-4f)
        t->amount = 0.0f;
    t->dust += (t->dust_t - t->dust) * 20.0f * inv;
    if (t->dust_t == 0.0f && t->dust < 1e-4f)
        t->dust = 0.0f;
    const float a = t->amount;

    t->wow += WOW_HZ * inv;
    if (t->wow >= 1.0f) t->wow -= 1.0f;
    t->flut += FLUT_HZ * inv;
    if (t->flut >= 1.0f) t->flut -= 1.0f;
    if (t->drift_n == 0u) {              /* a new place to wander to, twice a second */
        t->drift_t = rnd(&t->rng);
        t->drift_n = (uint32_t)(t->sr * 0.5f);
    }
    t->drift_n--;
    t->drift += (t->drift_t - t->drift) * 1.2f * inv;

    float move = WOW_DEPTH * (1.0f + topo_fsin(t->wow)) + FLUT_DEPTH * (1.0f + topo_fsin(t->flut)) +
                 DRIFT_DEPTH * (1.0f + t->drift);
    float d = BASE_DELAY + a * move;     /* at most 2 + 200 + 6 + 180 samples, inside the line */
    float k = 1.0f - 0.62f * a;          /* the highs: from untouched to about 3.4 kHz */
    for (int c = 0; c < 2; ++c) {
        t->line[c][t->w & MASK] = *io[c];
        float x = tap(t->line[c], t->w, d);
        float dr = 1.0f + 0.8f * a;      /* a little louder when quiet, rounded off when loud */
        x = x * dr / (1.0f + 0.9f * a * fm_fabsf(x));
        t->lp[c] += k * (x - t->lp[c]);
        *io[c] = t->lp[c];
    }
    t->w++;

    if (t->dust > 0.0f) {
        float g = t->dust * t->dust;     /* fine control at the quiet end */
        /* crackle: about nine ticks a second at random, mostly tiny, each on its own side */
        if ((rnd(&t->rng) + 1.0f) * 0.5f < 9.0f * inv) {
            float s = fm_fabsf(rnd(&t->rng)), p = 0.5f + 0.5f * rnd(&t->rng);
            s = 0.04f + 0.36f * s * s * s;
            t->crack[0] += s * (1.0f - 0.7f * p);
            t->crack[1] += s * (0.3f + 0.7f * p);
        }
        for (int c = 0; c < 2; ++c) {
            float n = rnd(&t->rng);
            *io[c] += g * (0.009f * n + t->crack[c] * rnd(&t->rng));
            t->crack[c] *= 0.965f;
            if (t->crack[c] < 1e-7f)     /* far below hearing: vanishingly small numbers are slow to work with */
                t->crack[c] = 0.0f;
        }
    }
}
