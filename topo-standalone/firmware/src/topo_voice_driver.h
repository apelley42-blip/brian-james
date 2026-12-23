#ifndef TOPO_VOICE_DRIVER_H
#define TOPO_VOICE_DRIVER_H

#include "topo_standalone_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TOPO_VOICE_SLOTS 8u       /* voices the garden may hold at once; the rest of the note is dropped */
#define TOPO_PENDING_MAX 64u      /* notes waiting for their start time (ratchet hits included) */

/* Called for each voice change. on = true starts midi_note on slot; on = false releases that slot. */
typedef void (*topo_voice_fn)(void *ctx, uint8_t slot, topo_garden_part_id_t part, uint8_t midi_note,
                              int16_t detune_cents, bool on);

typedef struct {
    bool active;
    topo_garden_part_id_t part;
    uint8_t midi_note;
    uint32_t off_ms;          /* when this voice is released */
} topo_voice_slot_t;

typedef struct {
    bool used;
    uint32_t at_ms;           /* when the note starts */
    uint32_t dur_ms;          /* how long it sounds */
    topo_garden_part_id_t part;
    uint8_t midi_note;
    int16_t detune_cents;
} topo_pending_note_t;

typedef struct {
    topo_voice_slot_t slots[TOPO_VOICE_SLOTS];
    topo_pending_note_t pending[TOPO_PENDING_MAX];
    uint32_t dropped;         /* notes lost: no free slot, or no room in the pending list */
} topo_voice_driver_t;

void topo_voice_driver_init(topo_voice_driver_t *drv);

/* Queues the events from one topo_scheduler_tick call. A note with hits > 1 is split into that many
 * gated retriggers across its step; a single note sounds for its full length. now_ms is the tick's time. */
void topo_voice_driver_feed(topo_voice_driver_t *drv, const topo_event_t *events, size_t n, uint32_t now_ms);

/* Starts the due notes and releases the finished ones, calling fn for each change. */
void topo_voice_driver_tick(topo_voice_driver_t *drv, uint32_t now_ms, void *ctx, topo_voice_fn fn);

/* Releases every sounding voice and drops the queue. Call when the garden stops. */
void topo_voice_driver_stop_all(topo_voice_driver_t *drv, void *ctx, topo_voice_fn fn);

size_t topo_voice_driver_active(const topo_voice_driver_t *drv);

#ifdef __cplusplus
}
#endif

#endif /* TOPO_VOICE_DRIVER_H */
