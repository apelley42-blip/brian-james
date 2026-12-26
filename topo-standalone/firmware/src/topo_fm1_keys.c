/* SPDX-License-Identifier: GPL-3.0-only
 * The keys, from the panel's scan to the pad and the lead:
 *   HOLD off   the keys play the pad; the lead is silent
 *   HOLD on    the pad keeps its chord and the keys play the lead (with no chord held, the lead alone)
 * ARP turns HOLD on as it goes down, keeping the keys that are down. With HOLD on, a tap turns it off; keys pressed
 * while ARP is down are a new chord instead, which takes over from the old one at its first note, and HOLD stays on. */
#include "topo_fm1_keys.h"
#include "topo_fm1_controls.h"

static uint32_t prev_notes, prev_arp;
static bool hold_on;
static bool was_on;                 /* HOLD was already on when ARP went down */
static bool new_chord;              /* a key has been pressed during this ARP */
static uint32_t chord_keys;         /* keys down for the pad's sake: they do not play the lead until pressed again */
/* the lead's keys that are down, in the order pressed: the last sounds, and letting go falls back to the one before */
static struct { uint8_t key, note; } lead[TOPO_FM1_KEY_COUNT];
static uint32_t lead_n;

static uint8_t note_of(uint32_t key) {
    return (uint8_t)((int)TOPO_FM1_FIRST_KEY_MIDI + (int)key + 12 * topo_fm1_octave);
}

/* the pad's chord is the keys that are down, at the present octave: those let go leave first, to make room */
static void chord_from(topo_keys_t *k, uint32_t notes) {
    for (uint32_t i = k->count; i-- > 0u;) {
        int key = (int)k->held[i] - (int)note_of(0);
        if (key < 0 || key >= (int)TOPO_FM1_KEY_COUNT || !((notes >> key) & 1u))
            topo_keys_release(k, k->held[i]);
    }
    for (uint32_t i = 0; i < TOPO_FM1_KEY_COUNT; ++i)
        if ((notes >> i) & 1u)
            topo_keys_press(k, note_of(i));
}

void topo_fm1_sync_keys(topo_keys_t *k, uint32_t notes, uint32_t buttons) {
    const uint32_t arp = (buttons >> TOPO_FM1_HOLD_BUTTON_BIT) & 1u, rise = notes & ~prev_notes;

    if (arp && !prev_arp) {
        was_on = hold_on;
        new_chord = false;
        if (!hold_on) {
            chord_from(k, notes);
            chord_keys = notes;
            hold_on = true;
        }
    } else if (!arp && prev_arp && was_on && !new_chord) {
        hold_on = false;                       /* a tap with no keys: HOLD off */
    }

    if (hold_on && arp && rise) {
        if (was_on && !new_chord)
            while (k->count)
                topo_keys_release(k, k->held[k->count - 1u]);
        new_chord = true;
        for (uint32_t i = 0; i < TOPO_FM1_KEY_COUNT; ++i)
            if ((rise >> i) & 1u)
                topo_keys_press(k, note_of(i));
        chord_keys |= rise;
    }
    chord_keys &= notes;

    if (!hold_on) {
        chord_from(k, notes);
        lead_n = 0;
    } else {
        uint32_t kept = 0;
        for (uint32_t j = 0; j < lead_n; ++j)
            if ((notes >> lead[j].key) & 1u)
                lead[kept++] = lead[j];
        lead_n = kept;
        for (uint32_t i = 0; i < TOPO_FM1_KEY_COUNT; ++i)
            if (!arp && ((rise & ~chord_keys) >> i) & 1u && lead_n < TOPO_FM1_KEY_COUNT) {
                lead[lead_n].key = (uint8_t)i;
                lead[lead_n++].note = note_of(i);
            }
    }
    if (lead_n)
        k->lead_note = lead[lead_n - 1u].note;
    k->lead_gate = lead_n != 0u;
    prev_notes = notes;
    prev_arp = arp;
    topo_keys_set_hold(k, hold_on);
}
