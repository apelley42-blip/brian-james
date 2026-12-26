/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_keys.h"

void topo_keys_init(topo_keys_t *k) {
    k->count = 0u;
    for (uint8_t v = 0; v < TOPO_DRONE_VOICES; ++v)
        k->voice_note[v] = 0u;
    k->hold_latched = false;
    k->one_finger = false;
    k->shape[0] = 3u; k->shape[1] = 7u; k->shape[2] = 10u; k->shape[3] = 14u;   /* a minor seventh, until one is taught */
    k->shape_n = 3u;
    k->lead_note = 0u;
    k->lead_gate = false;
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
    /* a note keeps its voice for as long as it is held */
    for (uint8_t v = 0; v < TOPO_DRONE_VOICES; ++v) {
        bool want = false;
        for (uint8_t i = 0; i < k->count; ++i)
            want = want || k->held[i] == k->voice_note[v];
        if (k->voice_note[v] && !want) {
            topo_drone_voice_event(d, v, k->voice_note[v], 0, false);
            k->voice_note[v] = 0u;
        }
    }
    /* a new note takes the free voice that has faded the furthest, so a chord let go rings on under the next one */
    for (uint8_t i = 0; i < k->count; ++i) {
        uint8_t note = k->held[i], best = TOPO_DRONE_VOICES;
        bool has = false;
        for (uint8_t v = 0; v < TOPO_DRONE_VOICES; ++v) {
            if (k->voice_note[v] == note)
                has = true;
            if (!k->voice_note[v] && (best == TOPO_DRONE_VOICES || d->v[v].env < d->v[best].env))
                best = v;
        }
        if (has || best == TOPO_DRONE_VOICES)
            continue;
        k->voice_note[best] = note;
        topo_drone_voice_event(d, best, note, 0, true);
    }
}
