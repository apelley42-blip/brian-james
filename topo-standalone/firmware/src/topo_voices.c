/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's garden voices (see topo_voices.h). Float. */
#include "topo_voices.h"
#include "topo_lut.h"

/* tanh for the voice saturators: x(27+x^2)/(27+9x^2), clamped at +-1 past |x| = 3 (within 2%% of tanh for |x| < 3) */
/* e^x for x <= 0: 2^(x log2 e) with a degree-4 polynomial for 2^f (relative error under 2e-4), and the power of two built from the exponent bits. Zero below -20. */
static inline float topo_fast_exp(float x) {
    union { float f; uint32_t u; } s;
    if (x <= -20.0f) return 0.0f;
    if (x > 0.0f) x = 0.0f;
    float y = x * 1.4426950f;
    float n = (float)(int32_t)(y - 1.0f);
    float f = y - n;
    float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f)));
    s.u = (uint32_t)((int32_t)n + 127) << 23;
    return p * s.f;
}

static inline float topo_fast_tanh(float x) {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
#include "fastmath.h"

#define TWO_PI 6.2831853f

static float noise_next(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    return (float)((int32_t)*s) * (1.0f / 2147483648.0f);
}

static float midi_hz(uint8_t midi, int16_t detune_cents) {
    return 440.0f * fm_powf(2.0f, ((float)midi - 69.0f) / 12.0f) * fm_powf(2.0f, (float)detune_cents / 1200.0f);
}

/* a one-pole coefficient for a cutoff in Hz */
static float lp_coef(float cutoff_hz, float sr) {
    return 1.0f - fm_expf(-TWO_PI * cutoff_hz / sr);
}

/* an exponential decay per sample for a time constant in seconds (to -60 dB) */
static float decay_k(float seconds, float sr) {
    return fm_expf(-6.9f / (seconds * sr));
}

void topo_voices_init(topo_voices_t *vs, float sample_rate) {
    vs->sample_rate = sample_rate;
    vs->dry_acc = vs->send_acc = 0.0f;
    for (uint32_t i = 0; i < TOPO_PART_COUNT; ++i) {
        vs->level[i] = 1.0f;                     /* as written: the dry and the send are the same signal */
        vs->wet[i] = 1.0f;
    }
    for (uint32_t i = 0; i < TOPO_VOICE_SLOTS; ++i) {
        topo_voice_t *v = &vs->v[i];
        v->on = false;
        v->kind = TV_NONE;
        v->midi = 0;
        v->part = 0;
        v->freq = 0.0f;
        v->phase[0] = v->phase[1] = v->phase[2] = 0.0f;
        v->sine_phase = 0.0f;
        v->env = 0.0f;
        v->t = 0.0f;
        v->lp1 = v->lp2 = v->lp3 = 0.0f;
        v->hp_lp = 0.0f;
        v->drift_phase = 0.0f;
        v->noise = 0x12345678u + i;
    }
}

void topo_voices_event(void *ctx, uint8_t slot, topo_garden_part_id_t part, uint8_t midi_note,
                       int16_t detune_cents, bool on) {
    topo_voices_t *vs = (topo_voices_t *)ctx;
    if (slot >= TOPO_VOICE_SLOTS)
        return;
    topo_voice_t *v = &vs->v[slot];
    if (!on) {
        /* the kit's one-shots decay on their own; the other voices are released */
        if (v->kind != TV_KIT)
            v->on = false;
        return;
    }
    switch (part) {
        case TOPO_PART_GLITCH: v->kind = TV_KIT; break;
        case TOPO_PART_STRINGS: v->kind = TV_STRINGS; break;
        case TOPO_PART_SHIMMER: v->kind = TV_BELL; break;
        case TOPO_PART_LOW_ANCHOR: v->kind = TV_SUB; break;
        case TOPO_PART_KALIMBA: v->kind = TV_PLUCK; break;
        default: v->kind = TV_NONE; return;      /* the drone's notes are not these voices */
    }
    v->midi = midi_note;
    v->part = (uint8_t)part;
    v->on = true;
    v->t = 0.0f;
    v->freq = midi_hz(midi_note, detune_cents);
    v->sine_phase = 0.0f;
    v->phase[0] = v->phase[1] = v->phase[2] = 0.0f;
    v->lp1 = v->lp2 = v->lp3 = 0.0f;
    if (v->kind == TV_KIT) {
        v->env = 1.0f;                           /* a fresh hit */
    } else if (v->kind == TV_PLUCK || v->kind == TV_BELL) {
        v->env = 1.0f;                           /* struck: no attack ramp */
    } else {
        v->env = 0.0f;                           /* strings and the sub swell in */
    }
}

/* Adds one voice's sample to the dry sum (by the part's level) and the send sum (by its wet amount). */
static void emit(topo_voices_t *vs, const topo_voice_t *v, float s) {
    vs->dry_acc += s * vs->level[v->part];
    vs->send_acc += s * vs->wet[v->part];
}

float topo_voices_send(const topo_voices_t *vs) {
    return vs->send_acc;
}

float topo_voices_sample(topo_voices_t *vs) {
    const float sr = vs->sample_rate;
    vs->dry_acc = 0.0f;
    vs->send_acc = 0.0f;
    for (uint32_t i = 0; i < TOPO_VOICE_SLOTS; ++i) {
        topo_voice_t *v = &vs->v[i];
        if (v->kind == TV_NONE)
            continue;
        if (!v->on && !(v->kind == TV_KIT && v->env > 1e-4f))
            continue;
        v->t += 1.0f / sr;
        float y = 0.0f;

        if (v->kind == TV_KIT) {
            if (v->midi == TOPO_VOICE_KIT_KICK) {
                /* a sine whose pitch falls from 150 Hz to 45 Hz over ~60 ms; a 0.5 s decay */
                float f = 45.0f + 105.0f * topo_fast_exp(-v->t * 28.0f);
                v->sine_phase += f / sr;
                if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
                y = topo_fsin(v->sine_phase) * 0.9f;
                v->env *= decay_k(0.5f, sr);
            } else if (v->midi == TOPO_VOICE_KIT_SNARE) {
                /* a 190 Hz body and noise; a 0.28 s decay */
                v->sine_phase += 190.0f / sr;
                if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
                y = topo_fsin(v->sine_phase) * 0.4f + noise_next(&v->noise) * 0.5f;
                v->env *= decay_k(0.28f, sr);
            } else {
                /* closed hat: high-passed noise; an 0.08 s decay */
                float nz = noise_next(&v->noise);
                v->hp_lp += 0.3f * (nz - v->hp_lp);
                y = (nz - v->hp_lp) * 0.6f;
                v->env *= decay_k(0.08f, sr);
            }
            /* washed out: a tanh drive, then a low-pass near 3.5 kHz */
            y = topo_fast_tanh(y * 3.0f) * 0.33f;
            v->lp1 += lp_coef(3500.0f, sr) * (y - v->lp1);
            y = v->lp1;
            if (v->env < 1e-4f) {
                v->env = 0.0f;
                v->on = false;
            }
            emit(vs, v, y * v->env * 0.6f);
            continue;
        }

        if (v->kind == TV_STRINGS) {
            float target = v->on ? 1.0f : 0.0f;
            float rate = v->on ? 1.0f / (0.3f * sr) : 1.0f / (0.5f * sr);
            v->env += (target - v->env) * rate;
            if (!v->on && v->env < 1e-4f) {
                v->env = 0.0f;
                v->kind = TV_NONE;
                continue;
            }
            /* analog drift: a few cents, slow, so the three saws wander against each other */
            v->drift_phase += 0.31f / sr;
            if (v->drift_phase >= 1.0f) v->drift_phase -= 1.0f;
            float drift = 1.0f + 0.0016f * topo_fsin(v->drift_phase);
            float detunes[3] = {1.0f, 1.0042f, 0.9958f};
            float saws = 0.0f;
            for (int k = 0; k < 3; ++k) {
                v->phase[k] += v->freq * detunes[k] * drift / sr;
                if (v->phase[k] >= 1.0f) v->phase[k] -= 1.0f;
                saws += 2.0f * v->phase[k] - 1.0f;
            }
            v->sine_phase += 2.0f * v->freq / sr;
            if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
            float raw = (saws / 3.0f) * 0.7f + topo_fsin(v->sine_phase) * 0.1f;
            v->lp1 += lp_coef(700.0f, sr) * (raw - v->lp1);
            v->lp2 += lp_coef(700.0f, sr) * (v->lp1 - v->lp2);
            v->lp3 += lp_coef(700.0f, sr) * (v->lp2 - v->lp3);
            float sat = topo_fast_tanh(v->lp3 * 1.6f) * 0.8f;
            emit(vs, v, (sat + noise_next(&v->noise) * 0.004f) * v->env * 0.35f * 2.0f);
            continue;
        }

        if (v->kind == TV_BELL) {
            /* FM bell: a sine carrier, modulated at a non-integer ratio (3.5) so the sidebands are inharmonic,
               like a struck bar. The index starts high (bright strike) and decays to a soft tone. */
            float k = v->on ? decay_k(1.2f, sr) : decay_k(0.25f, sr);
            v->env *= k;
            v->phase[0] += v->freq / sr;
            v->sine_phase += 3.5f * v->freq / sr;
            if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
            if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
            float index = 0.6f + 3.5f * topo_fast_exp(-v->t * 4.0f);
            y = topo_fsin(v->phase[0] + index * topo_fsin(v->sine_phase) * (1.0f / TWO_PI));
            if (v->env < 1e-4f) {
                v->env = 0.0f;
                v->kind = TV_NONE;
                continue;
            }
            emit(vs, v, y * v->env * 0.09f);
            continue;
        }

        if (v->kind == TV_SUB) {
            /* a soft sub: a sine and a little square, a slow swell and a long release */
            float target = v->on ? 1.0f : 0.0f;
            float rate = v->on ? 1.0f / (0.6f * sr) : 1.0f / (1.2f * sr);
            v->env += (target - v->env) * rate;
            if (!v->on && v->env < 1e-4f) {
                v->env = 0.0f;
                v->kind = TV_NONE;
                continue;
            }
            v->phase[0] += (v->freq * 0.5f) / sr;
            if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
            float sq = v->phase[0] < 0.5f ? 0.12f : -0.12f;
            y = topo_fsin(v->phase[0]) * 0.7f + sq;
            v->lp1 += lp_coef(300.0f, sr) * (y - v->lp1);
            emit(vs, v, v->lp1 * v->env * 0.2f);
            continue;
        }

        if (v->kind == TV_PLUCK) {
            /* FM kalimba: a sine carrier at 1x, modulated at 4x. The index drops fast, so the tine starts
               buzzy and settles to a pure tone, while the amplitude dies over ~0.9 s. */
            float k = v->on ? decay_k(0.9f, sr) : decay_k(0.1f, sr);
            v->env *= k;
            v->phase[0] += v->freq / sr;
            v->sine_phase += 4.0f * v->freq / sr;
            if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
            if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
            float index = 0.1f + 2.0f * topo_fast_exp(-v->t * 9.0f);
            y = topo_fsin(v->phase[0] + index * topo_fsin(v->sine_phase) * (1.0f / TWO_PI));
            if (v->env < 1e-4f) {
                v->env = 0.0f;
                v->kind = TV_NONE;
                continue;
            }
            emit(vs, v, y * v->env * 0.15f);
            continue;
        }
    }
    return vs->dry_acc;
}
