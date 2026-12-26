/* SPDX-License-Identifier: GPL-3.0-only
 * The TOPO drone, ported from Topo's drone_dsp.c (float) for the standalone. Eight voices, one per driver slot: each
 * held note is a voice, with its own drift, spread and filter, over a shared tape transport (brownian sag, wow at half
 * a bar, flutter at three per beat, all following the tempo). The drone's own 1 s tape echo is left out: the standalone's
 * ROOM, plate and echo do that job. Eleven engine modes, as drone_dsp.c. */
#ifndef TOPO_DRONE_H
#define TOPO_DRONE_H

#include <stdbool.h>
#include <stdint.h>
#define TOPO_DRONE_VOICES 8u     /* the drone's own voices, one per chord slot (up to five notes sound) */

typedef enum {
    TOPO_DRONE_PD_HYBRID = 0, TOPO_DRONE_TAPE_ORGAN, TOPO_DRONE_SOFT_TRI, TOPO_DRONE_FM_GLASS,
    TOPO_DRONE_DUAL_SAW_DARK, TOPO_DRONE_SPECTRAL_NOISE, TOPO_DRONE_PROPHET_BRASS, TOPO_DRONE_OB_PAD,
    TOPO_DRONE_SOLINA_STRING, TOPO_DRONE_VOX_CHOIR, TOPO_DRONE_MONO_SUB, TOPO_DRONE_COUNT
} topo_drone_engine_t;

typedef struct {
    bool on;
    float freq;            /* Hz, from the MIDI note and the driver's detune */
    float env;             /* 0..1: attack on, release off */
    float osc_phase, detune_phase, sub_phase, mod_phase, drift_phase;
    float lp[4];
    float bp1, bp2;
    float dv, inc, alpha, boost;   /* worked out every TOPO_DRONE_STEP samples: drift, pitch, filter, bloom */
} topo_drone_voice_t;

#define TOPO_DRONE_STEP 16u        /* the slow movements run at 2,756 Hz, the sound itself at 44.1 kHz */

typedef struct {
    float sample_rate;
    float bpm;
    topo_drone_engine_t engine;
    float detune, warb, flt, chor;      /* knobs, 0..1 */
    topo_drone_voice_t v[TOPO_DRONE_VOICES];
    float att, rel;                     /* 0..1: 0.02 to 2 s, and 0.05 to 3 s (to two thirds of the way) */
    float att_k, rel_k;                 /* the same as per-sample rates */
    float cut_mul;                      /* the filter sweep, as a factor on the cutoff (1 = none) */
    float wow_phase, flt_phase, brown_walk;
    uint32_t rng;
    uint32_t step;                      /* samples until the slow movements are next worked out */
} topo_drone_t;

void topo_drone_init(topo_drone_t *d, float sample_rate, float bpm);
void topo_drone_set_engine(topo_drone_t *d, topo_drone_engine_t e);
void topo_drone_set_env(topo_drone_t *d, float attack, float release);   /* 0..1 each */
void topo_drone_set_knobs(topo_drone_t *d, float detune, float warb, float flt, float chor);
/* The driver's voice callback: pass the drone as ctx. */
void topo_drone_voice_event(void *ctx, uint8_t slot, uint8_t midi_note, int16_t detune_cents, bool on);
/* One stereo sample of the drone. */
void topo_drone_sample(topo_drone_t *d, float *out_l, float *out_r);

#endif
