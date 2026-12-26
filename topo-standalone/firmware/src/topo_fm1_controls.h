/* SPDX-License-Identifier: GPL-3.0-only
 * Flat control mapping for the FM-1 standalone (the mapping and matrix ids follow Topo's panel.c).
 *   KNOB 1-4  drone detune, warble, filter, chorus
 *   ALGORITHM echo feedback
 *   PRESETS   drone engine, 11 modes, one detent each
 *   SELECT    reverb: OFF, ROOM, SPRING, PLATE
 *   OCT-/OCT+ transpose the keys by one octave, -2..+2
 *   ARP       HOLD (see topo_fm1_keys.c)
 *   FX        tapped: FREEZE, on and off
 *   SEQ       tapped: one-finger chords, on and off; a chord held as it goes on is the shape
 *   With FX held:
 *   SELECT    lead sound (topo_lead.h)
 *   KNOB 1-4  lead cutoff, resonance, glide, decay
 *   ALGORITHM tape amount (the whole mix)
 *   PRESETS   dust: hiss and crackle
 *   With LFO held:
 *   KNOB 1-4  pad filter sweep speed and depth, echo time, pad / lead balance
 *   SELECT    lead vibrato
 *   ALGORITHM loop level
 *   PRESETS   loop wear
 *   With SEQ held:
 *   KNOB 1-4  pad attack and release, lead attack and release
 *   SEL ENV EDIT GLO   four sounds: a tap brings one back, SAVE held and a tap keeps the present one there
 *   HOME      tapped: the start sound
 *   With HOME held:
 *   KNOB 1-4  crush, sub, tuning, the frozen wash's level
 *   REC PLAY  the lead loops (topo_loop.h); LFO held: reverse, half speed; SEQ held: REC removes the newest
 *   OCT-/OCT+ transpose the keys by one octave, -2..+2
 *   KEY HOLD  on ARP (see topo_fm1_keys.h)
 * MASTER is not an encoder in Topo's panel map, so it is left to the analogue path. */
#ifndef TOPO_FM1_CONTROLS_H
#define TOPO_FM1_CONTROLS_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_engine.h"

/* encoder roles, as Topo's panel.c enum (the index into the scanned delta array) */
enum { TOPO_FM1_ENC_SELECT, TOPO_FM1_ENC_ALGO, TOPO_FM1_ENC_PRESET,
       TOPO_FM1_ENC_K1, TOPO_FM1_ENC_K2, TOPO_FM1_ENC_K3, TOPO_FM1_ENC_K4, TOPO_FM1_ENC_COUNT };

/* button bits: Topo's matrix ids (panel.c PANEL_DEFAULT) */
#define TOPO_FM1_BTN_FX    2u
#define TOPO_FM1_BTN_OCTDN 0u
#define TOPO_FM1_BTN_OCTUP 1u
#define TOPO_FM1_BTN_SEL   3u
#define TOPO_FM1_BTN_ENV   4u
#define TOPO_FM1_BTN_LFO   5u
#define TOPO_FM1_BTN_EDIT  6u
#define TOPO_FM1_BTN_GLO   7u
#define TOPO_FM1_BTN_HOME  8u
#define TOPO_FM1_BTN_SAVE  9u
#define TOPO_FM1_BTN_SEQ   11u
#define TOPO_FM1_BTN_PLAY  12u
#define TOPO_FM1_BTN_REC   13u

typedef struct {
    float knob[4];          /* drone knobs, 0..1 */
    float feedback;         /* echo feedback, 0..0.9 */
    uint32_t model;         /* reverb model: topo_reverb_model_t */
    uint32_t prev_buttons;  /* last scan, for the button edges */
    int8_t load, save;      /* a sound asked for (0..3 a slot, 4 the start sound) or a slot to keep it in; -1 none.
                             * The app does it and sets it back to -1 */
    uint32_t page_ms;       /* when FX, HOME or SEQ went down */
    bool page_used;         /* something else was touched since, so letting go is not a tap */
} topo_fm1_controls_t;

/* the octave the keys are transposed by, read by topo_fm1_sync_keys */
extern volatile int8_t topo_fm1_octave;

void topo_fm1_controls_init(topo_fm1_controls_t *c);

/* one scan: enc[] is the signed detent count per encoder role since the last scan, buttons is fm1_in.buttons */
void topo_fm1_controls_update(topo_engine_t *e, topo_fm1_controls_t *c, const int32_t enc[TOPO_FM1_ENC_COUNT],
                              uint32_t buttons);

#endif
