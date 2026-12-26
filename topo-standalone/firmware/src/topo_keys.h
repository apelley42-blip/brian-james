/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's keys: the held notes set the drone's chord, and KEY HOLD (the latch) keeps them sounding
 * after release. Host-testable; the FM-1 calls the
 * same functions from its key scan. */
#ifndef TOPO_KEYS_H
#define TOPO_KEYS_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_drone.h"

#define TOPO_KEYS_MAX_CHORD 5u  /* the drone's chord: up to five held notes (the drone has eight voices) */

typedef struct {
    uint8_t held[TOPO_KEYS_MAX_CHORD];  /* held notes in press order */
    uint8_t count;
    uint8_t voice_note[TOPO_DRONE_VOICES];  /* the note each of the drone's voices is playing, 0 none */
    bool hold_latched;                  /* KEY HOLD */
    /* one-finger chords: each key plays the whole shape, as semitones above it */
    bool one_finger;
    uint8_t shape[TOPO_KEYS_MAX_CHORD - 1u], shape_n;
    /* the melody's own key state, apart from the chord: the note, and whether a key is down for it */
    uint8_t lead_note;
    bool lead_gate;
} topo_keys_t;

void topo_keys_init(topo_keys_t *k);
bool topo_keys_press(topo_keys_t *k, uint8_t midi);     /* false if the chord is full or the note is already held */
void topo_keys_release(topo_keys_t *k, uint8_t midi);
void topo_keys_set_hold(topo_keys_t *k, bool latched);
bool topo_keys_any_held(const topo_keys_t *k);
/* The held notes, sorted low to high, into out (at most TOPO_KEYS_MAX_CHORD). Returns how many. */
uint8_t topo_keys_chord(const topo_keys_t *k, uint8_t out[TOPO_KEYS_MAX_CHORD]);
/* Bring the drone in line with the held keys: notes that were added start, notes that were let go stop. */
void topo_keys_sync_drone(topo_keys_t *k, topo_drone_t *d);

#endif
