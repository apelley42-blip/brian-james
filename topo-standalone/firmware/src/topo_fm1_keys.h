/* SPDX-License-Identifier: GPL-3.0-only
 * Maps the FM-1's keys onto the standalone: key index k (0..26, chromatic from F3) is MIDI 53 + k, the same as
 * Topo's keyboard (seq.c kb_pitch). The standalone's chord is F3 A3 C4 E4 G4 = keys 0, 4, 7, 11, 14. */
#ifndef TOPO_FM1_KEYS_H
#define TOPO_FM1_KEYS_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_keys.h"

#define TOPO_FM1_FIRST_KEY_MIDI 53u   /* key 0 is F3 */
#define TOPO_FM1_KEY_COUNT 27u
/* the raw button bit that is KEY HOLD. Topo keeps its own hold as a menu setting, so this is the standalone's
 * choice: change it to the button the device should use (bit numbers as in fm1_in.buttons). */
#define TOPO_FM1_HOLD_BUTTON_BIT 10u   /* ARP: matrix id 10 in Topo panel.c PANEL_DEFAULT; a hardware calibration can move it */

/* Brings the keys in line with one scan: notes is fm1_in.notes (bit k = key k held), buttons is fm1_in.buttons.
 * Keys held beyond the chord limit are ignored. Pure, so the host tests can drive it. */
/* One-finger chords on or off. Going on with two or more notes in the chord, that chord is the shape from now on. */
void topo_fm1_one_finger(topo_keys_t *k);

void topo_fm1_sync_keys(topo_keys_t *k, uint32_t notes, uint32_t buttons);

#endif
