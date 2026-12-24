#include "topo_standalone_core.h"
#include "fastmath.h"

/* The garden's notes, as firmware/src/topo_garden.c has them. */
static const topo_garden_note_t k_shimmer_notes[] = {
    { 0u, 64u, 4u, 80u, 1u },   /* E4 */
    { 5u, 67u, 3u, 60u, 1u },   /* G4 */
    { 9u, 69u, 3u, 70u, 3u },   /* A4, 3 ratchet hits */
};

static const topo_garden_note_t k_low_anchor_notes[] = {
    { 0u, 36u, 11u, 0u,  1u },  /* C2, always */
    { 12u, 33u, 6u, 55u, 1u },  /* A1 */
    { 19u, 31u, 4u, 40u, 1u },  /* G1 */
};

static const topo_garden_note_t k_kalimba_notes[] = {
    { 0u, 72u, 1u, 70u, 1u },   /* C5 */
    { 3u, 79u, 1u, 50u, 2u },   /* G5, 2 ratchet hits */
    { 7u, 76u, 2u, 60u, 1u },   /* E5 */
    { 10u, 74u, 1u, 40u, 1u },  /* D5 */
    { 14u, 81u, 1u, 45u, 1u },  /* A5 */
};

/* GLITCH: a 16-step kit loop (kick 36, snare 38, closed hat 42). Probability and ratchet per hit
 * make the pattern drop out and stutter; the PROB epoch moves them each time round the loop. */
static const topo_garden_note_t k_glitch_notes[] = {
    { 0u,  36u, 1u, 0u,  1u },  /* kick on the one, always */
    { 6u,  36u, 1u, 45u, 1u },  /* ghost kick */
    { 4u,  38u, 1u, 0u,  1u },  /* snare on the two */
    { 12u, 38u, 1u, 60u, 2u },  /* snare on the four, doubled */
    { 2u,  42u, 1u, 70u, 1u },  /* closed hat */
    { 8u,  42u, 1u, 70u, 1u },
    { 10u, 42u, 1u, 55u, 3u },  /* stuttered hat */
    { 14u, 42u, 1u, 40u, 4u },  /* fill */
    { 15u, 38u, 1u, 30u, 3u },  /* fill */
};

/* STRINGS: a slow pad, four notes in a 32-step (eight-bar at quarter notes) loop. Tune on hardware. */
static const topo_garden_note_t k_strings_notes[] = {
    { 0u,  57u, 8u, 0u,  1u },  /* A3, always */
    { 8u,  62u, 8u, 0u,  1u },  /* D4 */
    { 16u, 64u, 8u, 70u, 1u },  /* E4 */
    { 24u, 60u, 8u, 0u,  1u },  /* C4 */
};

static const topo_part_budget_t k_budgets[TOPO_PART_COUNT] = {
    { 1u, 0u },      /* DRONE: held, not counted per note */
    { 3u, 40u },     /* SHIMMER */
    { 2u, 40u },     /* LOW ANCHOR */
    { 2u, 60u },     /* KALIMBA */
    { 3u, 170u },    /* GLITCH: 9 hits per 16 steps at full CHANCE (about 162 a minute) */
    { 2u, 24u },     /* STRINGS */
};

const topo_part_budget_t *topo_part_budget(topo_garden_part_id_t part) {
    return (part < TOPO_PART_COUNT) ? &k_budgets[part] : NULL;
}

static uint8_t clamp_prob_1_100(int v) {
    if (v < 1) return 1u;
    if (v > 100) return 100u;
    return (uint8_t)v;
}

uint8_t probability_for(uint8_t base_prob, uint32_t epoch) {
    if (base_prob == 0u) {
        return 0u; /* "Always" stays always */
    }
    switch (epoch % 3u) {
        case 0u: return clamp_prob_1_100((int)base_prob);
        case 1u: return clamp_prob_1_100((int)base_prob + 15);
        default: return clamp_prob_1_100((int)base_prob - 15);
    }
}

uint8_t ratchet_hits(uint8_t configured_hits) {
    return (configured_hits == 0u) ? 1u : configured_hits;
}

float cents_to_ratio(int16_t cents) {
    return fm_powf(2.0f, (float)cents / 1200.0f);
}

void topo_pool_init(topo_pool_allocator_t *pool, uint8_t *backing, size_t capacity) {
    pool->base = backing;
    pool->capacity = capacity;
    pool->used = 0u;
}

void *topo_pool_alloc(topo_pool_allocator_t *pool, size_t bytes, size_t align) {
    if (!pool || !pool->base || bytes == 0u) return NULL;
    if (align == 0u) align = 1u;

    size_t aligned_used = (pool->used + (align - 1u)) & ~(align - 1u);
    if (aligned_used > pool->capacity || bytes > pool->capacity - aligned_used) {
        return NULL;
    }

    size_t next_used = aligned_used + bytes;
    if ((pool->capacity - next_used) < TOPO_POOL_RESERVE_BYTES) {
        return NULL; /* the 8 KB free reserve */
    }

    void *ptr = pool->base + aligned_used;
    pool->used = next_used;
    return ptr;
}

void topo_pool_reset(topo_pool_allocator_t *pool) {
    if (pool) pool->used = 0u;
}

size_t topo_pool_used(const topo_pool_allocator_t *pool) {
    return pool ? pool->used : 0u;
}

size_t topo_pool_free(const topo_pool_allocator_t *pool) {
    if (!pool || pool->used > pool->capacity) return 0u;
    return pool->capacity - pool->used;
}

bool topo_pool_reserve_ok(const topo_pool_allocator_t *pool) {
    return topo_pool_free(pool) >= TOPO_POOL_RESERVE_BYTES;
}

/* Quarter-note steps at 72 BPM: 60 s / 72 = 833,333 us. Eighth: half of that. */
#define STEP_US_QUARTER 833333u
#define STEP_US_EIGHTH  416666u

static void reset_parts(topo_scheduler_t *sched) {
    sched->parts[TOPO_PART_DRONE] = (topo_garden_part_state_t){
        .id = TOPO_PART_DRONE, .loop_len = 0u, .step_us = 0u, .detune_cents = 0,
        .notes = NULL, .note_count = 0u
    };
    /* Each part's accumulator starts a full step, so step 0 fires on the first tick after a start. */
    sched->parts[TOPO_PART_SHIMMER] = (topo_garden_part_state_t){
        .id = TOPO_PART_SHIMMER, .loop_len = 13u, .step_us = STEP_US_QUARTER, .detune_cents = 7,
        .notes = k_shimmer_notes, .note_count = 3u, .accum_us = STEP_US_QUARTER
    };
    sched->parts[TOPO_PART_LOW_ANCHOR] = (topo_garden_part_state_t){
        .id = TOPO_PART_LOW_ANCHOR, .loop_len = 23u, .step_us = STEP_US_QUARTER, .detune_cents = -4,
        .notes = k_low_anchor_notes, .note_count = 3u, .accum_us = STEP_US_QUARTER
    };
    sched->parts[TOPO_PART_KALIMBA] = (topo_garden_part_state_t){
        .id = TOPO_PART_KALIMBA, .loop_len = 17u, .step_us = STEP_US_EIGHTH, .detune_cents = 3,
        .notes = k_kalimba_notes, .note_count = 5u, .accum_us = STEP_US_EIGHTH
    };
    /* STRINGS: quarter-note steps, a 32-step loop. */
    sched->parts[TOPO_PART_STRINGS] = (topo_garden_part_state_t){
        .id = TOPO_PART_STRINGS, .loop_len = 32u, .step_us = STEP_US_QUARTER, .detune_cents = -2,
        .notes = k_strings_notes, .note_count = 4u, .accum_us = STEP_US_QUARTER
    };
    /* GLITCH: sixteenth notes, half the eighth step. */
    sched->parts[TOPO_PART_GLITCH] = (topo_garden_part_state_t){
        .id = TOPO_PART_GLITCH, .loop_len = 16u, .step_us = STEP_US_EIGHTH / 2u, .detune_cents = 0,
        .notes = k_glitch_notes, .note_count = 9u, .accum_us = STEP_US_EIGHTH / 2u
    };
}

void topo_scheduler_init(topo_scheduler_t *sched) {
    sched->transport_running = false;
    sched->hold_latched = false;
    sched->key_active = false;
    sched->garden_active = false;
    sched->hold_start_ms = 0u;
    sched->last_tick_ms = 0u;
    sched->bpm = TOPO_GARDEN_BPM;
    sched->rng = NULL;
    for (uint32_t i = 0; i < TOPO_PART_COUNT; ++i) {
        sched->part_on[i] = true;
        sched->part_density[i] = 100u;
    }
    sched->density_random = true;
    sched->density_swell = true;
    reset_parts(sched);
}

void topo_scheduler_set_rng(topo_scheduler_t *sched, topo_rng_fn rng) {
    sched->rng = rng;
}

void topo_scheduler_set_key_state(topo_scheduler_t *sched, bool hold_latched, bool key_active, uint32_t now_ms) {
    bool prev_hold = sched->hold_latched;
    sched->hold_latched = hold_latched;
    sched->key_active = key_active;

    if (prev_hold && !hold_latched) {
        topo_scheduler_stop_garden(sched);
        sched->hold_start_ms = 0u;
    } else if (!prev_hold && hold_latched && key_active) {
        sched->hold_start_ms = now_ms;
    } else if (!key_active && !hold_latched) {
        sched->hold_start_ms = 0u;
    }
}

void topo_scheduler_start_garden(topo_scheduler_t *sched, uint32_t now_ms) {
    reset_parts(sched);
    sched->transport_running = true;
    sched->garden_active = true;
    sched->last_tick_ms = now_ms;
}

void topo_scheduler_stop_garden(topo_scheduler_t *sched) {
    sched->garden_active = false;
    sched->transport_running = false;
}

/* Fires the notes that start at the part's current step, then moves on. Returns how many were written. */
static size_t fire_step(topo_scheduler_t *sched, topo_garden_part_state_t *p,
                        topo_event_t *events, size_t max_events) {
    size_t n = 0;
    if (p->step_pos == 0u) {
        if (p->loops_started++ > 0u)
            p->epoch++;                       /* a loop top: the PROBs shift (not on the first loop) */
        /* a random density factor for this loop, 85..115 %, so each pass through the loop differs */
        p->roll_pct = (sched->density_random && sched->rng) ? (uint8_t)(85u + sched->rng() % 31u) : 100u;
    }
    if (!sched->part_on[p->id])
        return 0;                             /* muted: the clock runs on, nothing sounds */
    /* density: the knob, times the loop's random factor, times (if on) a slow swell of +-20 % over 16 s of the clock */
    uint32_t dens = (uint32_t)sched->part_density[p->id] * p->roll_pct / 100u;
    if (sched->density_swell) {
        float swell = fm_sinf(6.2831853f * (float)(sched->last_tick_ms % 16000u) / 16000.0f);
        dens = (uint32_t)((float)dens * (1.0f + 0.2f * swell));
    }
    for (uint8_t k = 0; k < p->note_count; ++k) {
        const topo_garden_note_t *note = &p->notes[k];
        if (note->start_step != p->step_pos)
            continue;
        uint32_t roll = sched->rng ? sched->rng() % 100u : 0u;
        uint32_t chance = note->base_prob ? probability_for(note->base_prob, p->epoch) : 100u;
        if (note->base_prob) {                /* density moves only the gated notes; the always-on ones stay */
            chance = chance * dens / 100u;
            if (chance > 100u)
                chance = 100u;
        }
        if (roll >= chance)
            continue;                         /* this time the note is left out */
        if (n < max_events) {
            events[n].part = p->id;
            events[n].midi_note = note->midi_note;
            events[n].steps = note->steps;
            events[n].hits = ratchet_hits(note->ratchet_hits);
            events[n].detune_cents = p->detune_cents;
            events[n].step_us = p->step_us;
            n++;
        }
    }
    return n;
}

size_t topo_scheduler_tick(topo_scheduler_t *sched, uint32_t now_ms, topo_event_t *events, size_t max_events) {
    size_t n = 0;

    if (!sched->garden_active && sched->hold_latched && sched->key_active) {
        if ((now_ms - sched->hold_start_ms) >= TOPO_GARDEN_START_MS) {
            topo_scheduler_start_garden(sched, now_ms);
            return 0;
        }
    }

    if (!sched->garden_active) {
        sched->last_tick_ms = now_ms;
        return 0;
    }

    uint32_t dt_us = (now_ms - sched->last_tick_ms) * 1000u;
    sched->last_tick_ms = now_ms;

    for (int i = TOPO_PART_SHIMMER; i < TOPO_PART_COUNT; ++i) {
        topo_garden_part_state_t *p = &sched->parts[i];
        p->accum_us += dt_us;
        while (p->accum_us >= p->step_us) {
            p->accum_us -= p->step_us;
            n += fire_step(sched, p, events + n, max_events > n ? max_events - n : 0u);
            p->step_pos++;
            if (p->step_pos >= p->loop_len)
                p->step_pos = 0u;
        }
    }
    return n;
}

int16_t topo_active_detune_cents(const topo_scheduler_t *sched, topo_garden_part_id_t part) {
    if (!sched || !sched->garden_active || part >= TOPO_PART_COUNT) return 0;
    return sched->parts[part].detune_cents;
}
