/* SPDX-License-Identifier: GPL-3.0-only
 * Flat control mapping for the FM-1 standalone (the mapping and matrix ids follow Topo's panel.c).
 *   KNOB 1-4  drone detune, warble, filter, chorus
 *   ALGORITHM echo feedback
 *   PRESETS   echo head position
 *   SELECT    reverb model (ROOM / SPRING)
 *   FX        reverb on / off (on release, unless a FX chord was used)
 *   PLAY      garden start / stop
 *   OCT-/OCT+ transpose the keys by one octave, -2..+2
 *   KEY HOLD  on ARP (see topo_fm1_keys.h)
 *
 *   Garden mix, with FX held (the FX chord):
 *   SELECT    moves the part cursor: SHIMMER, LOW ANCHOR, KALIMBA, GLITCH, STRINGS
 *   ALGORITHM level of the cursor part (dry)
 *   PRESETS   wet send of the cursor part (room and echo)
 *   KNOB 1    density of the cursor part (100 % = as written; the gated notes only)
 *   KNOB 2    clock swell on / off (all parts)
 *   KNOB 3    loop randomness on / off (all parts)
 *   KNOB 4    still the drone's chorus
 *   KEYS 0-4  mute or unmute one part each: F3 SHIMMER, F#3 LOW ANCHOR, G3 KALIMBA, G#3 GLITCH, A3 STRINGS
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
#define TOPO_FM1_BTN_PLAY  12u
#define TOPO_FM1_BTN_OCTDN 0u
#define TOPO_FM1_BTN_OCTUP 1u

/* the garden parts the cursor visits, in order (DRONE has no voices of its own, so it is not on the list) */
#define TOPO_FM1_CURSOR_PARTS 5u

typedef struct {
    float knob[4];          /* drone knobs, 0..1 */
    float feedback;         /* echo feedback, 0..0.9 */
    float head;             /* echo head position, 0..1 */
    uint32_t model;         /* reverb model: TOPO_REVERB_ROOM or TOPO_REVERB_SPRING */
    uint32_t prev_buttons;  /* last scan, for the button edges */
    uint32_t prev_keys;     /* last scan's held keys, as a bit per key (0..26), for the key edges */
    uint8_t cursor;         /* the garden part the FX chord edits, 0..TOPO_FM1_CURSOR_PARTS-1 */
    bool fx_chord;          /* a FX chord was used during this hold, so releasing FX does not toggle the reverb */
} topo_fm1_controls_t;

/* the octave the keys are transposed by, read by topo_fm1_sync_keys */
extern volatile int8_t topo_fm1_octave;

void topo_fm1_controls_init(topo_fm1_controls_t *c);

/* one scan: enc[] is the signed detent count per encoder role since the last scan, buttons is fm1_in.buttons */
void topo_fm1_controls_update(topo_engine_t *e, topo_fm1_controls_t *c, const int32_t enc[TOPO_FM1_ENC_COUNT],
                              uint32_t buttons);

#endif
