/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_keys.h"

void topo_keys_init(topo_keys_t *k) {
    k->count = 0u;
    k->synced_count = 0u;
    k->hold_latched = false;
}

bool topo_keys_press(topo_keys_t *k, uint8_t midi) {
    for (uint8_t i = 0; i < k->count; ++i)
        if (k->held[i] == midi)
            return false;
    if (k->count >= TOPO_KEYS_MAX_CHORD)
        return false;
    k->held[k->count++] = midi;
    return true;
}

void topo_keys_release(topo_keys_t *k, uint8_t midi) {
    for (uint8_t i = 0; i < k->count; ++i) {
        if (k->held[i] == midi) {
            for (uint8_t j = i; j + 1u < k->count; ++j)
                k->held[j] = k->held[j + 1u];
            k->count--;
            return;
        }
    }
}

void topo_keys_set_hold(topo_keys_t *k, bool latched) {
    k->hold_latched = latched;
}

bool topo_keys_any_held(const topo_keys_t *k) {
    return k->count > 0u;
}

uint8_t topo_keys_chord(const topo_keys_t *k, uint8_t out[TOPO_KEYS_MAX_CHORD]) {
    uint8_t n = k->count;
    for (uint8_t i = 0; i < n; ++i)
        out[i] = k->held[i];
    /* insertion sort: at most four notes */
    for (uint8_t i = 1; i < n; ++i) {
        uint8_t v = out[i];
        uint8_t j = i;
        while (j > 0u && out[j - 1u] > v) {
            out[j] = out[j - 1u];
            --j;
        }
        out[j] = v;
    }
    return n;
}

void topo_keys_sync_drone(topo_keys_t *k, topo_drone_t *d) {
    uint8_t chord[TOPO_KEYS_MAX_CHORD];
    uint8_t n = topo_keys_chord(k, chord);
    /* slot i plays the i-th note of the chord; a slot whose note changed is retriggered */
    for (uint8_t i = 0; i < TOPO_KEYS_MAX_CHORD; ++i) {
        bool was = i < k->synced_count;
        bool now = i < n;
        if (was && (!now || k->synced[i] != chord[i]))
            topo_drone_voice_event(d, i, k->synced[i], 0, false);
        if (now && (!was || k->synced[i] != chord[i]))
            topo_drone_voice_event(d, i, chord[i], 0, true);
    }
    for (uint8_t i = 0; i < n; ++i)
        k->synced[i] = chord[i];
    k->synced_count = n;
}
