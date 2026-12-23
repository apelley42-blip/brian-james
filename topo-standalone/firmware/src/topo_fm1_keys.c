/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_fm1_keys.h"
#include "topo_fm1_controls.h"

/* the octave the keys were last sounded at: when it changes, the held notes are released at the old pitch first */
static int8_t sounding_octave = 0;
/* KEY HOLD is a latch: each press of its button toggles it, as Topo's KEY HOLD does */
static uint8_t hold_on = 0;
static uint32_t hold_prev = 0;

void topo_fm1_sync_keys(topo_keys_t *k, uint32_t notes, uint32_t buttons) {
    int8_t oct = topo_fm1_octave;
    uint32_t hold_now = (buttons >> TOPO_FM1_HOLD_BUTTON_BIT) & 1u;
    if (hold_now && !hold_prev)
        hold_on = !hold_on;
    hold_prev = hold_now;
    if (oct != sounding_octave) {
        for (uint32_t i = 0; i < TOPO_FM1_KEY_COUNT; ++i)
            topo_keys_release(k, (uint8_t)(TOPO_FM1_FIRST_KEY_MIDI + i + 12 * sounding_octave));
        sounding_octave = oct;
    }
    /* release first, so a freed slot can take a new note in the same scan */
    for (uint32_t i = 0; i < TOPO_FM1_KEY_COUNT; ++i) {
        uint8_t midi = (uint8_t)(TOPO_FM1_FIRST_KEY_MIDI + i + 12 * oct);
        if (!((notes >> i) & 1u))
            topo_keys_release(k, midi);
    }
    for (uint32_t i = 0; i < TOPO_FM1_KEY_COUNT; ++i) {
        uint8_t midi = (uint8_t)(TOPO_FM1_FIRST_KEY_MIDI + i + 12 * oct);
        if ((notes >> i) & 1u)
            topo_keys_press(k, midi);
    }
    topo_keys_set_hold(k, hold_on != 0);
}
