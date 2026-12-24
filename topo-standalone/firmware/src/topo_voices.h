/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's garden voices, in float (the FM-1 has a single-precision FPU). The voice is chosen by the part:
 *  - GLITCH: a kit. Kick (a sine with a falling pitch), snare (a sine body and noise), closed hat (high-passed noise),
 *    picked by MIDI note (36, 38, 42). One-shots, washed out by a tanh drive and a low-pass.
 *  - STRINGS: three detuned saws and an octave sine through a darker three-pole low-pass, with analog drift.
 *  - SHIMMER: a glass bell, a sine with a 2x partial, decaying over about a second.
 *  - LOW ANCHOR: a soft sub, a sine with a little square, a slow swell and a long release.
 *  - KALIMBA: a plucked tine, a sine with a 4x partial that dies fast, over a short decay.
 * The driver gives the part with each change; DRONE notes are the drone's (topo_drone.h), not these voices. */
#ifndef TOPO_VOICES_H
#define TOPO_VOICES_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_standalone_core.h"
#include "topo_voice_driver.h"

#define TOPO_VOICE_KIT_KICK 36u
#define TOPO_VOICE_KIT_SNARE 38u
#define TOPO_VOICE_KIT_HAT 42u

typedef enum { TV_NONE = 0, TV_KIT, TV_STRINGS, TV_BELL, TV_SUB, TV_PLUCK } topo_voice_kind_t;

typedef struct {
    bool on;
    topo_voice_kind_t kind;
    uint8_t midi;
    float freq;           /* Hz, detune included */
    float phase[3];       /* saws (strings), the carrier (bell, pluck, sub) */
    float sine_phase;     /* the second partial, the octave sine, the kit's body */
    float env;            /* amplitude, 0..1 */
    float t;              /* seconds since the hit (one-shots and decaying voices) */
    float lp1, lp2, lp3;  /* the low-passes */
    float hp_lp;          /* the hat's high-pass state */
    float drift_phase;    /* the strings' analog drift */
    uint32_t noise;       /* LCG state */
    uint8_t part;         /* the garden part that started this voice: its level and wet send apply */
} topo_voice_t;

typedef struct {
    topo_voice_t v[TOPO_VOICE_SLOTS];
    float sample_rate;
    float level[TOPO_PART_COUNT];   /* per part: how much goes straight to the dry mix, 0..1.5 (1 = as written) */
    float wet[TOPO_PART_COUNT];     /* per part: how much goes to the room and echo sends, 0..1 (1 = as written) */
    float dry_acc, send_acc;        /* the last sample's dry and send sums */
} topo_voices_t;

void topo_voices_init(topo_voices_t *vs, float sample_rate);
/* The driver's voice callback: pass the bank as ctx. */
void topo_voices_event(void *ctx, uint8_t slot, topo_garden_part_id_t part, uint8_t midi_note,
                       int16_t detune_cents, bool on);
/* One sample of every sounding voice, summed by each part's level (about -1 .. 1 before the reverbs). */
float topo_voices_sample(topo_voices_t *vs);
/* The same sample summed by each part's wet send, for the room and echo. */
float topo_voices_send(const topo_voices_t *vs);

#endif
