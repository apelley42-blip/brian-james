/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_lead.h"
#include "topo_lut.h"
#include "fastmath.h"

#define LEAD_TWO_PI 6.2831853f
#define LEAD_ENV_OPEN 5.0f           /* a new note opens the filter to this many times its cutoff more */

#define LEAD_VIB_HZ 5.3f
#define LEAD_VIB_WAIT_S 0.30f        /* it starts this long into a note, */
#define LEAD_VIB_RISE_S 0.60f        /* and takes this long to reach its depth: */
#define LEAD_VIB_DEPTH 0.029f        /* about 50 cents each way at full */

static const char *const LEAD_NAME[TOPO_LEAD_COUNT] = {"SINE", "SAW", "SQUARE", "PLUCK", "BELL", "FLUTE", "VOICE"};

void topo_lead_init(topo_lead_t *l, float sr) {
    l->sr = sr;
    l->freq = l->target = 440.0f;
    l->phase = l->phase2 = 0.0f;
    l->env = l->fenv = 0.0f;
    l->ic1 = l->ic2 = 0.0f;
    l->bend = 1.0f;
    l->slop = 0.0f;
    l->f1[0] = l->f1[1] = l->f2[0] = l->f2[1] = 0.0f;
    l->breath = 0.0f;
    l->rng = 0x2F6E2B1u;
    l->vib = 0.35f;
    l->vib_t = l->vib_p = 0.0f;
    topo_lut_init();
    l->attack = l->gate = false;
    l->note = 0;
    l->shape = TOPO_LEAD_SINE;
    topo_lead_set_param(l, TOPO_LEAD_CUTOFF, 0.45f);
    topo_lead_set_param(l, TOPO_LEAD_RESO, 0.60f);
    topo_lead_set_param(l, TOPO_LEAD_GLIDE, 0.25f);
    topo_lead_set_param(l, TOPO_LEAD_DECAY, 0.45f);
    topo_lead_set_env(l, 0.20f, 0.57f);
    l->cut = l->cut_t;
    l->damp = l->damp_t;
}

void topo_lead_set_env(topo_lead_t *l, float attack, float release) {
    l->att = attack < 0.0f ? 0.0f : (attack > 1.0f ? 1.0f : attack);
    l->rel = release < 0.0f ? 0.0f : (release > 1.0f ? 1.0f : release);
    l->att_k = 1.0f / (0.002f * fm_exp2f(9.97f * l->att) * l->sr);
    l->rel_k = 1.0f / (0.02f * fm_exp2f(7.23f * l->rel) * l->sr);
}

void topo_lead_set_param(topo_lead_t *l, uint32_t which, float v) {
    if (which >= TOPO_LEAD_PARAMS)
        return;
    v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    l->param[which] = v;
    switch (which) {
    case TOPO_LEAD_CUTOFF: l->cut_t = 80.0f * fm_exp2f(7.0f * v); break;          /* 80 Hz to 10 kHz */
    case TOPO_LEAD_RESO:   l->damp_t = 1.9f - 1.75f * v; break;
    case TOPO_LEAD_GLIDE:  l->glide_k = v <= 0.0f ? 1.0f : 1.0f / (1.0f + 0.4f * v * v * l->sr); break;  /* to 0.4 s */
    default:               l->decay_k = 1.0f / (0.05f * fm_exp2f(5.6f * v) * l->sr); break;              /* 0.05 to 2.4 s */
    }
}

void topo_lead_set_shape(topo_lead_t *l, uint32_t shape) {
    l->shape = (uint8_t)(shape % TOPO_LEAD_COUNT);
}

const char *topo_lead_shape_name(uint32_t shape) {
    return LEAD_NAME[shape % TOPO_LEAD_COUNT];
}

static float rnd(uint32_t *s) {      /* -1..1 */
    *s = *s * 1664525u + 1013904223u;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}

void topo_lead_note_on(topo_lead_t *l, uint8_t midi) {
    l->target = 440.0f * fm_exp2f(((float)midi - 69.0f + 0.25f * l->slop * rnd(&l->rng)) / 12.0f);
    if (!l->gate)
        l->freq = l->target;         /* only overlapping notes glide */
    l->note = midi;
    l->gate = true;
    l->attack = true;                /* rises from the present level, so a new note never clicks */
    l->fenv = 1.0f;
    l->vib_t = l->vib_p = 0.0f;
}

void topo_lead_note_off(topo_lead_t *l) {
    l->gate = false;
}

/* rounds the jump of a saw or square over one sample each side, which removes most of the aliasing */
static float blep(float p, float dt) {
    if (p < dt) { p /= dt; return p + p - p * p - 1.0f; }
    if (p > 1.0f - dt) { p = (p - 1.0f) / dt; return p * p + p + p + 1.0f; }
    return 0.0f;
}

static float square(float p, float dt) {
    float q = p + 0.5f;
    if (q >= 1.0f) q -= 1.0f;
    return (p < 0.5f ? 1.0f : -1.0f) + blep(p, dt) - blep(q, dt);
}

/* one resonance of the voice: a band-pass at hz, unity at its peak */
static float formant(float s[2], float x, float hz, float inv) {
    float g = 0.5f * LEAD_TWO_PI * hz * inv, damp = 0.16f;
    float a1 = 1.0f / (1.0f + g * (g + damp));
    float v1 = a1 * (s[0] + g * (x - s[1])), v2 = s[1] + g * v1;
    s[0] = 2.0f * v1 - s[0];
    s[1] = 2.0f * v2 - s[1];
    return v1 * damp;
}

float topo_lead_sample(topo_lead_t *l) {
    const float inv = 1.0f / l->sr;
    if (l->gate && l->attack) {
        l->env += l->att_k;
        if (l->env >= 1.0f) { l->env = 1.0f; l->attack = false; }
    } else if (l->shape == TOPO_LEAD_PLUCK) {
        l->env -= l->env * l->decay_k;
    } else if (l->shape == TOPO_LEAD_BELL) {
        l->env -= l->env * l->decay_k * (l->gate ? 0.35f : 0.7f);      /* a bell rings longer than a pluck */
    } else if (!l->gate) {
        l->env -= l->rel_k;
    }
    if (l->env < 1e-5f) {
        l->env = 0.0f;
        l->ic1 = l->ic2 = 0.0f;
        l->f1[0] = l->f1[1] = l->f2[0] = l->f2[1] = 0.0f;
        return 0.0f;
    }
    l->freq += (l->target - l->freq) * l->glide_k;
    float vib = 0.0f;
    if (l->vib_t < LEAD_VIB_WAIT_S + LEAD_VIB_RISE_S)
        l->vib_t += inv;
    if (l->vib_t > LEAD_VIB_WAIT_S) {
        l->vib_p += LEAD_VIB_HZ * inv;
        if (l->vib_p >= 1.0f) l->vib_p -= 1.0f;
        vib = l->vib * LEAD_VIB_DEPTH * (l->vib_t - LEAD_VIB_WAIT_S) / LEAD_VIB_RISE_S * topo_fsin(l->vib_p);
    }
    const float dt = l->freq * l->bend * (1.0f + vib) * inv;
    /* the sub octave, the bell's ringing partner, or about 7 cents up */
    const float ratio2 = l->shape == TOPO_LEAD_SAW ? 0.5f : l->shape == TOPO_LEAD_BELL ? 3.503f : 1.004f;
    l->phase += dt;
    if (l->phase >= 1.0f) l->phase -= 1.0f;
    l->phase2 += dt * ratio2;
    if (l->phase2 >= 1.0f) l->phase2 -= (float)(int32_t)l->phase2;

    float x;
    switch (l->shape) {
    case TOPO_LEAD_SAW:              /* with a square an octave below */
        x = 0.6f * (2.0f * l->phase - 1.0f - blep(l->phase, dt)) + 0.3f * square(l->phase2, dt * 0.5f);
        break;
    case TOPO_LEAD_SQUARE:
        x = 0.6f * square(l->phase, dt);
        break;
    case TOPO_LEAD_PLUCK:
        x = 0.9f * fm_sinf(LEAD_TWO_PI * l->phase);
        break;
    case TOPO_LEAD_BELL:             /* one sine bending another, less as the note rings on */
        x = l->phase + (0.05f + 0.30f * l->fenv) * topo_fsin(l->phase2);
        x = 0.9f * topo_fsin(x - fm_floorf(x));
        break;
    case TOPO_LEAD_FLUTE: {          /* nearly a sine, with air: more of it as the note begins */
        float p3 = l->phase * 3.0f;
        l->breath += 0.25f * (rnd(&l->rng) - l->breath);
        x = 0.8f * topo_fsin(l->phase) + 0.10f * topo_fsin(p3 - (float)(int32_t)p3) + (0.10f + 0.35f * l->fenv) * l->breath;
        break;
    }
    case TOPO_LEAD_VOICE: {          /* a buzz through two resonances that open from oo to ah */
        float o = 1.0f - l->fenv;
        x = 2.0f * l->phase - 1.0f - blep(l->phase, dt);
        x = 1.9f * formant(l->f1, x, 330.0f + 370.0f * o, inv) + 1.6f * formant(l->f2, x, 800.0f + 380.0f * o, inv) + 0.05f * x;
        break;
    }
    default:
        x = 0.45f * (fm_sinf(LEAD_TWO_PI * l->phase) + fm_sinf(LEAD_TWO_PI * l->phase2));
        break;
    }

    /* a resonant 12 dB/oct low-pass (a trapezoidal state-variable filter). It never closes below the note's own
     * pitch, so CUTOFF at 0 is dark, not silent. */
    l->fenv -= l->fenv * l->decay_k;
    l->cut += (l->cut_t - l->cut) * 60.0f * inv;
    l->damp += (l->damp_t - l->damp) * 60.0f * inv;
    float w = 0.5f * LEAD_TWO_PI * (l->freq + l->cut * (1.0f + LEAD_ENV_OPEN * l->fenv)) * inv;
    if (w > 0.7f) w = 0.7f;
    float g = w + w * w * w / 3.0f;                          /* tan(w), near enough this low */
    float a1 = 1.0f / (1.0f + g * (g + l->damp));
    float v1 = a1 * (l->ic1 + g * (x - l->ic2));
    float v2 = l->ic2 + g * v1;
    l->ic1 = 2.0f * v1 - l->ic1;
    l->ic2 = 2.0f * v2 - l->ic2;
    v2 = v2 / (1.0f + 0.35f * fm_fabsf(v2));                 /* holds the resonance's peaks down */
    return 0.45f * l->env * v2;
}
