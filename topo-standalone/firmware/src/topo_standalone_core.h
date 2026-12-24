#ifndef TOPO_STANDALONE_CORE_H
#define TOPO_STANDALONE_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TOPO_STANDALONE_NAME "Brian James"
#define TOPO_STANDALONE_VERSION "0.1"
#define TOPO_POOL_RESERVE_BYTES 8192u
#define TOPO_GARDEN_BPM 72u
#define TOPO_GARDEN_START_MS 20000u
#define TOPO_MAX_EVENTS 64u

/* One note of a garden loop. */
typedef struct {
    uint8_t start_step;   /* step within the loop where the note starts */
    uint8_t midi_note;
    uint8_t steps;        /* length in steps (1: not tied) */
    uint8_t base_prob;    /* 0 = always, 1..100 = probability % */
    uint8_t ratchet_hits; /* 0 or 1 = normal, >1 = retriggers within the step */
} topo_garden_note_t;

typedef enum {
    TOPO_PART_DRONE = 0,
    TOPO_PART_SHIMMER,
    TOPO_PART_LOW_ANCHOR,
    TOPO_PART_KALIMBA,
    TOPO_PART_GLITCH,           /* sixteenth-note kit loop with CHANCE and RATCH per hit */
    TOPO_PART_STRINGS,          /* slow string pad, one note per chord change */
    TOPO_PART_COUNT
} topo_garden_part_id_t;

typedef struct {
    topo_garden_part_id_t id;
    uint16_t loop_len;          /* steps per loop */
    uint32_t step_us;           /* one step, in microseconds (quarter or eighth at the garden's BPM) */
    int16_t detune_cents;
    uint8_t note_count;
    const topo_garden_note_t *notes;
    uint16_t step_pos;          /* the next step to fire, 0-based within the loop */
    uint32_t epoch;             /* PROB shift: +1 at each loop top after the first loop of a start */
    uint32_t loops_started;     /* loop tops seen since the start (the first does not count as a shift) */
    uint32_t accum_us;          /* time owed to the next step */
    uint8_t roll_pct;           /* this loop's random density factor, 85..115 (set at each loop top) */
} topo_garden_part_state_t;

/* A note to play, produced by topo_scheduler_tick. */
typedef struct {
    topo_garden_part_id_t part;
    uint8_t midi_note;
    uint8_t steps;              /* length in steps */
    uint8_t hits;               /* 1 = one note, more = retriggers within the step */
    int16_t detune_cents;
    uint32_t step_us;           /* the part's step length, so ratchets can be timed */
} topo_event_t;

typedef uint32_t (*topo_rng_fn)(void);   /* returns any 32-bit value; used for the PROB roll */

typedef struct {
    bool transport_running;
    bool hold_latched;
    bool key_active;            /* any note sounding (a key down, or a note held by KEY HOLD) */
    bool garden_active;
    uint32_t hold_start_ms;
    uint32_t last_tick_ms;
    uint16_t bpm;
    topo_rng_fn rng;            /* NULL: every roll is 0, so every note plays */
    bool part_on[TOPO_PART_COUNT];        /* false: the part keeps its clock but plays nothing */
    uint8_t part_density[TOPO_PART_COUNT];/* 0..200 %, 100 = as written; scales the gated notes' chance */
    bool density_random;        /* each loop draws a random factor, 85..115 % (off: 100 %) */
    bool density_swell;         /* a slow +-20 % swell over 16 s of the clock (off: none) */
    topo_garden_part_state_t parts[TOPO_PART_COUNT];
} topo_scheduler_t;

typedef struct {
    uint8_t *base;
    size_t capacity;
    size_t used;
} topo_pool_allocator_t;

/* Pure helpers */
uint8_t probability_for(uint8_t base_prob, uint32_t epoch);
uint8_t ratchet_hits(uint8_t configured_hits);
float cents_to_ratio(int16_t cents);

/* Pool allocator (enforces the 8 KB free reserve) */
void topo_pool_init(topo_pool_allocator_t *pool, uint8_t *backing, size_t capacity);
void *topo_pool_alloc(topo_pool_allocator_t *pool, size_t bytes, size_t align);
void topo_pool_reset(topo_pool_allocator_t *pool);
size_t topo_pool_used(const topo_pool_allocator_t *pool);
size_t topo_pool_free(const topo_pool_allocator_t *pool);
bool topo_pool_reserve_ok(const topo_pool_allocator_t *pool);

/* Garden scheduler: the clock is passed in as milliseconds, so the tests can drive it. */
void topo_scheduler_init(topo_scheduler_t *sched);
void topo_scheduler_set_rng(topo_scheduler_t *sched, topo_rng_fn rng);
void topo_scheduler_set_key_state(topo_scheduler_t *sched, bool hold_latched, bool key_active, uint32_t now_ms);
void topo_scheduler_start_garden(topo_scheduler_t *sched, uint32_t now_ms);
void topo_scheduler_stop_garden(topo_scheduler_t *sched);

/* Advances the garden to now_ms. Writes the notes that start in that time into events (at most max_events;
 * any beyond that are dropped, the loops still advance). Returns how many were written. */
size_t topo_scheduler_tick(topo_scheduler_t *sched, uint32_t now_ms, topo_event_t *events, size_t max_events);

/* Per-part CPU budget, checked on the host: the most voices a part may hold at once and the most
 * notes it may start in a minute. Real FM-1 CPU is still unmeasured, so these are the stand-in. */
typedef struct {
    uint8_t max_voices;
    uint16_t max_notes_per_min;
} topo_part_budget_t;

const topo_part_budget_t *topo_part_budget(topo_garden_part_id_t part);

int16_t topo_active_detune_cents(const topo_scheduler_t *sched, topo_garden_part_id_t part);

#ifdef __cplusplus
}
#endif

#endif /* TOPO_STANDALONE_CORE_H */
