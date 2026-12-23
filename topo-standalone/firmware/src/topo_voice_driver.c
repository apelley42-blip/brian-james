#include "topo_voice_driver.h"

void topo_voice_driver_init(topo_voice_driver_t *drv) {
    for (size_t i = 0; i < TOPO_VOICE_SLOTS; ++i)
        drv->slots[i] = (topo_voice_slot_t){ .active = false, .midi_note = 0u, .off_ms = 0u };
    for (size_t i = 0; i < TOPO_PENDING_MAX; ++i)
        drv->pending[i].used = false;
    drv->dropped = 0u;
}

static void queue_note(topo_voice_driver_t *drv, uint32_t at_ms, uint32_t dur_ms,
                       topo_garden_part_id_t part, uint8_t midi_note, int16_t detune_cents) {
    for (size_t i = 0; i < TOPO_PENDING_MAX; ++i) {
        if (!drv->pending[i].used) {
            drv->pending[i] = (topo_pending_note_t){
                .used = true, .at_ms = at_ms, .dur_ms = dur_ms,
                .part = part, .midi_note = midi_note, .detune_cents = detune_cents
            };
            return;
        }
    }
    drv->dropped++;
}

void topo_voice_driver_feed(topo_voice_driver_t *drv, const topo_event_t *events, size_t n, uint32_t now_ms) {
    for (size_t i = 0; i < n; ++i) {
        const topo_event_t *e = &events[i];
        uint8_t hits = e->hits ? e->hits : 1u;
        if (hits == 1u) {
            uint32_t dur_ms = (uint32_t)(((uint64_t)e->steps * e->step_us) / 1000u);
            queue_note(drv, now_ms, dur_ms, e->part, e->midi_note, e->detune_cents);
            continue;
        }
        /* Ratchet: hits gated retriggers, each 75% of its slice of the step */
        uint32_t slice_us = e->step_us / hits;
        for (uint8_t h = 0; h < hits; ++h) {
            uint32_t at_ms = now_ms + (uint32_t)(((uint64_t)h * slice_us) / 1000u);
            uint32_t dur_ms = (uint32_t)(((uint64_t)slice_us * 3u) / 4u / 1000u);
            queue_note(drv, at_ms, dur_ms, e->part, e->midi_note, e->detune_cents);
        }
    }
}

static int free_slot(const topo_voice_driver_t *drv) {
    for (size_t i = 0; i < TOPO_VOICE_SLOTS; ++i)
        if (!drv->slots[i].active)
            return (int)i;
    return -1;
}

void topo_voice_driver_tick(topo_voice_driver_t *drv, uint32_t now_ms, void *ctx, topo_voice_fn fn) {
    /* Releases first, so a slot freed now can take a note starting now */
    for (size_t i = 0; i < TOPO_VOICE_SLOTS; ++i) {
        topo_voice_slot_t *s = &drv->slots[i];
        if (s->active && s->off_ms <= now_ms) {
            s->active = false;
            if (fn)
                fn(ctx, (uint8_t)i, s->part, s->midi_note, 0, false);
        }
    }
    for (size_t p = 0; p < TOPO_PENDING_MAX; ++p) {
        topo_pending_note_t *n = &drv->pending[p];
        if (!n->used || n->at_ms > now_ms)
            continue;
        n->used = false;
        int slot = free_slot(drv);
        if (slot < 0) {
            drv->dropped++;
            continue;
        }
        topo_voice_slot_t *s = &drv->slots[slot];
        s->active = true;
        s->part = n->part;
        s->midi_note = n->midi_note;
        s->off_ms = n->at_ms + n->dur_ms;
        if (fn)
            fn(ctx, (uint8_t)slot, n->part, n->midi_note, n->detune_cents, true);
    }
}

void topo_voice_driver_stop_all(topo_voice_driver_t *drv, void *ctx, topo_voice_fn fn) {
    for (size_t i = 0; i < TOPO_VOICE_SLOTS; ++i) {
        if (drv->slots[i].active) {
            drv->slots[i].active = false;
            if (fn)
                fn(ctx, (uint8_t)i, drv->slots[i].part, drv->slots[i].midi_note, 0, false);
        }
    }
    for (size_t p = 0; p < TOPO_PENDING_MAX; ++p)
        drv->pending[p].used = false;
}

size_t topo_voice_driver_active(const topo_voice_driver_t *drv) {
    size_t n = 0;
    for (size_t i = 0; i < TOPO_VOICE_SLOTS; ++i)
        if (drv->slots[i].active)
            n++;
    return n;
}
