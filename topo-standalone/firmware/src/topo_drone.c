/* SPDX-License-Identifier: GPL-3.0-only
 * The TOPO drone, ported from Topo's drone_dsp.c (see topo_drone.h). Float. */
#include "topo_drone.h"
#include "topo_lut.h"
#include "fastmath.h"

#define TWO_PI 6.2831853f
#define MAX_DETUNE_CENTS 35.0f
#define FIXED_TIMB 0.24f
#define ATTACK_S 0.25f
#define RELEASE_S 0.6f

/* 8 voices: the drift multipliers and spread (-1 .. 1) of the four in drone_dsp.c, and four more to match. */
static const float DRIFT_MULT[TOPO_DRONE_VOICES] = {0.37f, 0.23f, 0.19f, 0.13f, 0.31f, 0.27f, 0.17f, 0.11f};
static const float VOICE_SPREAD[TOPO_DRONE_VOICES] = {-1.0f, -0.35f, 0.40f, 1.0f, -0.7f, 0.1f, 0.65f, -0.1f};

static float wrap(float p) {
    p -= fm_floorf(p);
    return p;
}
static float fsin(float p) { return topo_fsin(p); }
static float tri(float p) { p = wrap(p); return 1.0f - 4.0f * fm_fabsf(p - 0.5f); }
static float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
static float soft_clip(float x) { return x / (1.0f + fm_fabsf(x)); }
static float rand_bipolar(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    return ((float)(*s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

void topo_drone_init(topo_drone_t *d, float sample_rate, float bpm) {
    topo_lut_init();
    { uint8_t *z = (uint8_t *)d; for (uint32_t i = 0; i < sizeof *d; i++) z[i] = 0; }
    d->sample_rate = sample_rate > 1000.0f ? sample_rate : 44100.0f;
    d->bpm = clampf(bpm, 30.0f, 240.0f);
    d->engine = TOPO_DRONE_PD_HYBRID;
    d->detune = 0.25f;
    d->warb = 0.72f;
    d->flt = 0.38f;
    d->chor = 0.60f;
    d->rng = 0x1984BEEFu;
    for (uint32_t v = 0; v < TOPO_DRONE_VOICES; ++v)
        d->v[v].drift_phase = (float)v * 0.23f;
}

void topo_drone_set_engine(topo_drone_t *d, topo_drone_engine_t e) {
    if ((int)e >= 0 && e < TOPO_DRONE_COUNT)
        d->engine = e;
}

void topo_drone_set_knobs(topo_drone_t *d, float detune, float warb, float flt, float chor) {
    d->detune = clampf(detune, 0.0f, 1.0f);
    d->warb = clampf(warb, 0.0f, 1.0f);
    d->flt = clampf(flt, 0.0f, 1.0f);
    d->chor = clampf(chor, 0.0f, 1.0f);
}

void topo_drone_voice_event(void *ctx, uint8_t slot, uint8_t midi_note, int16_t detune_cents, bool on) {
    topo_drone_t *d = (topo_drone_t *)ctx;
    if (slot >= TOPO_DRONE_VOICES)
        return;
    topo_drone_voice_t *v = &d->v[slot];
    v->on = on;
    if (on) {
        v->freq = 440.0f * fm_powf(2.0f, ((float)midi_note - 69.0f) / 12.0f) * fm_powf(2.0f, (float)detune_cents / 1200.0f);
        if (v->env < 1e-4f)
            v->env = 0.0f;                      /* the attack starts from where the voice is */
    }
}

void topo_drone_sample(topo_drone_t *d, float *out_l, float *out_r) {
    const float sr = d->sample_rate, inv_sr = 1.0f / sr;
    const float bps = d->bpm / 60.0f, bar_hz = bps / 4.0f;

    /* the shared tape: brownian sag, wow at half a bar, flutter at three per beat */
    float r_brown = rand_bipolar(&d->rng);
    d->brown_walk = clampf((d->brown_walk + r_brown * 0.00035f * d->warb) * 0.99992f, -1.0f, 1.0f);
    float wow_hz = fm_maxf(0.15f, bar_hz * 0.5f * (1.0f + 0.06f * d->brown_walk));
    float flt_hz = fm_maxf(1.0f, bps * 3.0f * (1.0f + 0.08f * d->brown_walk));
    d->wow_phase = wrap(d->wow_phase + wow_hz * inv_sr);
    d->flt_phase = wrap(d->flt_phase + flt_hz * inv_sr);
    float wow = fsin(d->wow_phase);
    float flutter = fsin(d->flt_phase) * (0.55f + 0.25f * d->brown_walk);
    float tape_cents = (wow * 16.0f + flutter * 7.5f + d->brown_walk * 7.0f) * d->warb;

    float mix_l = 0.0f, mix_r = 0.0f;
    for (uint32_t i = 0; i < TOPO_DRONE_VOICES; ++i) {
        topo_drone_voice_t *v = &d->v[i];
        /* the envelope: a quick attack, a slow release */
        float target = v->on ? 1.0f : 0.0f;
        v->env += (target - v->env) * (v->on ? 1.0f / (ATTACK_S * sr) : 1.0f / (RELEASE_S * sr));
        if (!v->on && v->env < 1e-4f) {
            v->env = 0.0f;
            continue;
        }
        float rate = fm_maxf(0.015f, bar_hz * DRIFT_MULT[i] * (0.65f + d->chor * 0.7f));
        v->drift_phase = wrap(v->drift_phase + rate * inv_sr);
        float dv = fsin(v->drift_phase);
        float det_cents = VOICE_SPREAD[i] * d->detune * MAX_DETUNE_CENTS;
        float cents = tape_cents + dv * 3.5f * d->warb + det_cents;
        float freq = v->freq * topo_cents_ratio(cents);

        v->osc_phase = wrap(v->osc_phase + freq * inv_sr);
        v->sub_phase = wrap(v->sub_phase + freq * 0.5f * inv_sr);
        v->detune_phase = wrap(v->detune_phase + freq * 1.0065f * inv_sr);
        float p = v->osc_phase, p2 = v->detune_phase;
        float sub_sq = (v->sub_phase < 0.5f) ? 0.14f : -0.14f;
        float saw = (p * 2.0f - 1.0f) * 0.35f;

        float x = 0.0f, cut_boost = 0.0f;
        switch (d->engine) {
            case TOPO_DRONE_TAPE_ORGAN: {
                float h1 = fsin(p), h2 = fsin(p * 2.0f) * 0.32f, h3 = fsin(p * 3.0f) * 0.12f;
                x = (h1 + h2 + h3) * 0.65f;
                break;
            }
            case TOPO_DRONE_SOFT_TRI:
                x = tri(p) * 0.75f + fsin(v->sub_phase) * 0.35f;
                break;
            case TOPO_DRONE_FM_GLASS: {
                v->mod_phase = wrap(v->mod_phase + freq * 2.0f * inv_sr);
                float idx = (0.4f + 0.9f * (0.5f + 0.5f * dv) * d->chor) / TWO_PI;
                x = fsin(p + idx * fsin(v->mod_phase)) * 0.75f;
                break;
            }
            case TOPO_DRONE_DUAL_SAW_DARK: {
                float saw2 = (p2 * 2.0f - 1.0f) * 0.35f;
                x = (saw + saw2) * 0.75f + sub_sq * 0.5f;
                break;
            }
            case TOPO_DRONE_SPECTRAL_NOISE: {
                float n_val = rand_bipolar(&d->rng);
                float a_bp = clampf(0.02f + d->flt * 0.12f + dv * 0.02f, 0.01f, 0.25f);
                v->bp1 += a_bp * (n_val - v->bp1);
                x = v->bp1 * 2.4f + fsin(p) * 0.15f;
                break;
            }
            case TOPO_DRONE_PROPHET_BRASS: {
                float saw2 = (p2 * 2.0f - 1.0f) * 0.42f;
                float width = clampf(0.18f + 0.14f * dv, 0.06f, 0.45f);
                float pulse = (p < width) ? 0.38f : -0.38f;
                float bloom = 0.5f + 0.5f * dv;
                x = (saw * 1.1f + saw2 + pulse * (0.5f + 0.5f * bloom)) * 0.55f;
                cut_boost = bloom * 480.0f;
                break;
            }
            case TOPO_DRONE_OB_PAD: {
                float saw2 = (p2 * 2.0f - 1.0f) * 0.35f;
                x = (saw + saw2) * 0.5f + tri(p * 0.5f) * 0.45f;
                break;
            }
            case TOPO_DRONE_SOLINA_STRING: {
                float oct = fsin(p * 2.0f) * 0.25f;
                x = (tri(p) * 0.65f + tri(p2) * 0.35f + oct) * 0.7f;
                break;
            }
            case TOPO_DRONE_VOX_CHOIR: {
                float src = (saw + tri(p2)) * 0.5f;
                v->bp1 += 0.045f * (src - v->bp1);
                v->bp2 += 0.14f * (src - v->bp2);
                x = (v->bp1 * 1.6f + v->bp2 * 1.1f) * 0.75f;
                break;
            }
            case TOPO_DRONE_MONO_SUB:
                x = fsin(v->sub_phase) * 0.65f + sub_sq * 0.65f;
                break;
            case TOPO_DRONE_PD_HYBRID:
            default: {
                float warp = clampf(0.25f + 0.20f * dv, 0.05f, 0.95f);
                float pd_p = (p < warp) ? (p / warp) * 0.5f : 0.5f + ((p - warp) / (1.0f - warp)) * 0.5f;
                float pd_osc = fsin(pd_p);
                float tb = clampf(FIXED_TIMB + dv * 0.14f, 0.0f, 1.0f);
                x = (1.0f - tb) * (pd_osc * 0.82f + sub_sq) + tb * (saw * 0.75f + pd_osc * 0.25f + sub_sq * 0.4f);
                break;
            }
        }

        /* a 24 dB/oct low-pass: four one-pole stages */
        float cut_hz = 190.0f + cut_boost + d->flt * 1150.0f * (1.0f + dv * 0.3f);
        float alpha = clampf(TWO_PI * cut_hz * inv_sr, 0.005f, 0.85f);
        for (int k = 0; k < 4; ++k) {
            v->lp[k] += alpha * (x - v->lp[k]);
            x = v->lp[k];
        }

        x *= v->env;
        float pan = (float)i / (float)(TOPO_DRONE_VOICES - 1);
        mix_l += x * (1.0f - pan * 0.65f);
        mix_r += x * (0.35f + pan * 0.65f);
    }

    float hiss = rand_bipolar(&d->rng) * 0.0035f * d->warb;
    *out_l = soft_clip(mix_l * 0.28f) + hiss;
    *out_r = soft_clip(mix_r * 0.28f) + hiss;
}
