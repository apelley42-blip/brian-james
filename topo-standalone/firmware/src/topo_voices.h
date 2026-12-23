/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's two garden voices, in float (the FM-1 has a single-precision FPU):
 *  - STRINGS: three detuned saws around the note plus an octave sine, a two-pole low-pass, a slow attack and a
 *    release. Its sound follows Topo's STRNG mode (eng_topo.c), without the drift and breathing.
 *  - GLITCH kit: kick (a sine with a falling pitch), snare (a sine body and noise), closed hat (high-passed noise).
 *    Its voices follow the drum design in Topo's drum_voice.c, simplified to the three lanes the glitch part plays.
 * The voice driver gives slot, MIDI note and detune; kit notes (36 kick, 38 snare, 42 hat) are one-shots, and every
 * other note is a string. */
#ifndef TOPO_VOICES_H
#define TOPO_VOICES_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_voice_driver.h"

#define TOPO_VOICE_KIT_KICK 36u
#define TOPO_VOICE_KIT_SNARE 38u
#define TOPO_VOICE_KIT_HAT 42u

typedef struct {
    bool on;
    bool kit;             /* kit voices are one-shots */
    uint8_t midi;
    float freq;           /* strings: the note's frequency, detune included */
    float phase[3];       /* saws */
    float sine_phase;     /* the octave sine (strings), the body (snare), the pitch sweep (kick) */
    float env;            /* amplitude, 0..1 */
    float t;              /* seconds since the hit (kit) */
    float lp1, lp2, lp3;  /* the strings' low-pass; the kit's wash uses lp1 */
    float hp_lp;          /* the hat's high-pass state */
    uint32_t noise;       /* LCG state for the kit's noise */
    float drift_phase;    /* the strings' slow analog pitch drift */
} topo_voice_t;

typedef struct {
    topo_voice_t v[TOPO_VOICE_SLOTS];
    float sample_rate;
} topo_voices_t;

void topo_voices_init(topo_voices_t *vs, float sample_rate);
/* The driver's callback: pass the bank as ctx. */
void topo_voices_event(void *ctx, uint8_t slot, uint8_t midi_note, int16_t detune_cents, bool on);
/* One sample of every sounding voice, summed (about -1 .. 1 before the reverbs). */
float topo_voices_sample(topo_voices_t *vs);

#endif
