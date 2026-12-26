/* SPDX-License-Identifier: GPL-3.0-only
 * A whole sound: every setting that can be turned, so it can be kept in a slot and brought back. All fields are four
 * bytes, so two sounds can be compared and stored as they lie. The held chord, octave and loop are not part of it. */
#ifndef TOPO_SOUND_H
#define TOPO_SOUND_H

#include <stdint.h>
#include "topo_engine.h"
#include "topo_fm1_controls.h"

typedef struct {
    uint32_t pad, lead, model, reverb_on;
    float knob[4], lead_param[TOPO_LEAD_PARAMS];
    float feedback, tape, dust;
    float sweep_rate, sweep_depth, echo_time, balance;
    float loop_level, loop_wear;
    float pad_att, pad_rel, lead_att, lead_rel, vibrato;
    float crush, sub, tuning, freeze_level;
    uint32_t one_finger, shape;   /* shape: up to four intervals of 6 bits, their count above them */  /* new fields go at the end: app.c reads older, shorter sounds */
} topo_sound_t;

#define TOPO_SOUND_SLOTS 4u
#define TOPO_SOUND_V2_WORDS 21u      /* the words of a sound up to loop_wear */
#define TOPO_SOUND_V3_WORDS 26u      /* and up to vibrato */

extern const topo_sound_t TOPO_SOUND_START;                      /* what the synth starts with, and HOME */
extern const topo_sound_t TOPO_SOUND_FACTORY[TOPO_SOUND_SLOTS];  /* the slots before anything is saved to them */

void topo_sound_get(topo_sound_t *s, const topo_engine_t *e, const topo_fm1_controls_t *c);
void topo_sound_set(const topo_sound_t *s, topo_engine_t *e, topo_fm1_controls_t *c);

#endif
