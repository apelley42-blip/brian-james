/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's two garden voices (see topo_voices.h). Float. */
#include "topo_voices.h"
#include <math.h>

#define TWO_PI 6.2831853f

static bool is_kit(uint8_t midi) {
    return midi == TOPO_VOICE_KIT_KICK || midi == TOPO_VOICE_KIT_SNARE || midi == TOPO_VOICE_KIT_HAT;
}

static float noise_next(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    return (float)((int32_t)*s) * (1.0f / 2147483648.0f);
}

void topo_voices_init(topo_voices_t *vs, float sample_rate) {
    vs->sample_rate = sample_rate;
    for (uint32_t i = 0; i < TOPO_VOICE_SLOTS; ++i) {
        topo_voice_t *v = &vs->v[i];
        v->on = false;
        v->kit = false;
        v->midi = 0;
        v->freq = 0.0f;
        v->phase[0] = v->phase[1] = v->phase[2] = 0.0f;
        v->sine_phase = 0.0f;
        v->env = 0.0f;
        v->t = 0.0f;
        v->lp1 = v->lp2 = 0.0f;
        v->hp_lp = 0.0f;
        v->noise = 0x12345678u + (uint32_t)i;
        v->drift_phase = 0.0f;
    }
}

void topo_voices_event(void *ctx, uint8_t slot, uint8_t midi_note, int16_t detune_cents, bool on) {
    topo_voices_t *vs = (topo_voices_t *)ctx;
    if (slot >= TOPO_VOICE_SLOTS)
        return;
    topo_voice_t *v = &vs->v[slot];
    if (!on) {
        /* kit one-shots decay on their own; a string is released */
        if (!v->kit)
            v->on = false;
        return;
    }
    v->kit = is_kit(midi_note);
    v->midi = midi_note;
    v->on = true;
    v->t = 0.0f;
    if (v->kit) {
        v->env = 1.0f;                       /* a fresh hit */
        v->sine_phase = 0.0f;
        v->phase[0] = 0.0f;
    } else {
        v->freq = 440.0f * powf(2.0f, ((float)midi_note - 69.0f) / 12.0f) * powf(2.0f, (float)detune_cents / 1200.0f);
        v->env = 0.0f;                       /* a string swells in from silence */
        v->lp1 = v->lp2 = v->lp3 = 0.0f;
    }
}

float topo_voices_sample(topo_voices_t *vs) {
    float sr = vs->sample_rate, out = 0.0f;
    for (uint32_t i = 0; i < TOPO_VOICE_SLOTS; ++i) {
        topo_voice_t *v = &vs->v[i];
        if (!v->on && !(v->kit && v->env > 1e-4f))
            continue;
        if (v->kit) {
            v->t += 1.0f / sr;
            float y = 0.0f;
            if (v->midi == TOPO_VOICE_KIT_KICK) {
                /* a sine whose pitch falls from 150 Hz to 45 Hz over ~60 ms, a 0.35 s decay */
                float f = 45.0f + 105.0f * expf(-v->t * 28.0f);
                v->sine_phase += f / sr;
                if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
                y = sinf(TWO_PI * v->sine_phase) * 0.9f;
                v->env *= expf(-1.0f / (0.5f * sr) * 6.9f);
            } else if (v->midi == TOPO_VOICE_KIT_SNARE) {
                /* a 190 Hz body and noise, a 0.18 s decay */
                v->sine_phase += 190.0f / sr;
                if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
                float body = sinf(TWO_PI * v->sine_phase) * 0.4f;
                float nz = noise_next(&v->noise) * 0.5f;
                y = body + nz;
                v->env *= expf(-1.0f / (0.28f * sr) * 6.9f);
            } else {
                /* closed hat: high-passed noise, a 0.05 s decay */
                float nz = noise_next(&v->noise);
                v->hp_lp += 0.3f * (nz - v->hp_lp);
                y = (nz - v->hp_lp) * 0.6f;
                v->env *= expf(-1.0f / (0.08f * sr) * 6.9f);
            }
            /* saturation: a tanh drive for grit, then a one-pole low-pass near 3.5 kHz for the washed-out tone */
            y = tanhf(y * 3.0f) * 0.33f;
            float ka = 1.0f - expf(-TWO_PI * 3500.0f / sr);
            v->lp1 += ka * (y - v->lp1);
            y = v->lp1;
            if (v->env < 1e-4f) {
                v->env = 0.0f;
                v->on = false;
            }
            out += y * v->env * 0.6f;
        } else {
            /* strings: attack 0.3 s to full, release 0.5 s after the driver's off */
            float target = v->on ? 1.0f : 0.0f;
            float rate = v->on ? 1.0f / (0.3f * sr) : 1.0f / (0.5f * sr);
            v->env += (target - v->env) * rate;
            if (!v->on && v->env < 1e-4f) {
                v->env = 0.0f;
                v->kit = false;
                continue;
            }
            /* analog: a slow drift of a few cents, its own rate per voice, so the three saws wander against each other */
            v->drift_phase += 0.31f / sr;
            if (v->drift_phase >= 1.0f) v->drift_phase -= 1.0f;
            float drift = 1.0f + 0.0016f * sinf(TWO_PI * v->drift_phase + (float)i * 1.3f);
            float detunes[3] = {1.0f, 1.0042f, 0.9958f};   /* the saws: the note, and +-7 cents */
            float saws = 0.0f;
            for (int k = 0; k < 3; ++k) {
                v->phase[k] += v->freq * detunes[k] * drift / sr;
                if (v->phase[k] >= 1.0f) v->phase[k] -= 1.0f;
                saws += 2.0f * v->phase[k] - 1.0f;
            }
            v->sine_phase += 2.0f * v->freq / sr;           /* the octave sine */
            if (v->sine_phase >= 1.0f) v->sine_phase -= 1.0f;
            float raw = (saws / 3.0f) * 0.7f + sinf(TWO_PI * v->sine_phase) * 0.1f;
            /* a three-pole low-pass near 700 Hz: darker than before */
            float a = 1.0f - expf(-TWO_PI * 700.0f / sr);
            v->lp1 += a * (raw - v->lp1);
            v->lp2 += a * (v->lp1 - v->lp2);
            v->lp3 += a * (v->lp2 - v->lp3);
            /* analog: a soft saturation of the filter's output, and a little hiss under it */
            float sat = tanhf(v->lp3 * 1.6f) * 0.8f;
            float hiss = noise_next(&v->noise) * 0.004f;
            out += (sat + hiss) * v->env * 0.35f;
        }
    }
    return out * 2.0f;   /* makeup gain after the drum saturation and the darker strings */
}
