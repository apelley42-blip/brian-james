#include "topo_standalone_core.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static uint32_t rng_zero(void) { return 0u; }   /* every PROB roll is 0: every note plays */
static uint32_t rng_high(void) { return 99u; }  /* every PROB roll is 99: notes with PROB below 99 are left out */

static size_t count_note(const topo_event_t *ev, size_t n, topo_garden_part_id_t part, uint8_t midi) {
    size_t c = 0;
    for (size_t i = 0; i < n; ++i)
        if (ev[i].part == part && ev[i].midi_note == midi)
            c++;
    return c;
}

static const topo_event_t *find_note(const topo_event_t *ev, size_t n, uint8_t midi) {
    for (size_t i = 0; i < n; ++i)
        if (ev[i].midi_note == midi)
            return &ev[i];
    return NULL;
}

static topo_event_t g_ev[TOPO_MAX_EVENTS];

int main(void) {
    topo_scheduler_t s;
    topo_scheduler_init(&s);

    /* 1. Power-on silence and 72 BPM */
    assert(!s.transport_running);
    assert(!s.garden_active);
    assert(s.bpm == 72u);
    assert(topo_active_detune_cents(&s, TOPO_PART_SHIMMER) == 0);
    assert(topo_scheduler_tick(&s, 30000u, g_ev, TOPO_MAX_EVENTS) == 0);   /* nothing sounds with hold off */

    /* 2. Hold off: a key down does not start the garden */
    topo_scheduler_set_key_state(&s, false, true, 1000u);
    topo_scheduler_tick(&s, 30000u, g_ev, TOPO_MAX_EVENTS);
    assert(!s.garden_active);

    /* 3. Hold latched: 19.999 s no, 20 s yes */
    topo_scheduler_set_key_state(&s, true, true, 1000u);
    topo_scheduler_tick(&s, 19999u + 1000u, g_ev, TOPO_MAX_EVENTS);
    assert(!s.garden_active);
    topo_scheduler_tick(&s, 21000u, g_ev, TOPO_MAX_EVENTS);
    assert(s.garden_active);
    assert(s.transport_running);

    /* 4. Turning hold off stops the garden */
    topo_scheduler_set_key_state(&s, false, false, 22000u);
    assert(!s.garden_active);
    assert(!s.transport_running);

    /* 5. A second start runs the loops from step 0, epoch 0 */
    topo_scheduler_start_garden(&s, 30000u);
    assert(s.parts[TOPO_PART_SHIMMER].step_pos == 0u);
    assert(s.parts[TOPO_PART_SHIMMER].epoch == 0u);

    /* 6. Probability shifts (pure) */
    assert(probability_for(80u, 0u) == 80u);
    assert(probability_for(80u, 1u) == 95u);
    assert(probability_for(80u, 2u) == 65u);
    assert(probability_for(0u, 2u) == 0u);

    /* 7. Ratchets (pure) */
    assert(ratchet_hits(3u) == 3u);
    assert(ratchet_hits(2u) == 2u);

    /* 8. Detune only while the garden runs */
    assert(topo_active_detune_cents(&s, TOPO_PART_SHIMMER) == 7);
    assert(topo_active_detune_cents(&s, TOPO_PART_LOW_ANCHOR) == -4);
    assert(topo_active_detune_cents(&s, TOPO_PART_KALIMBA) == 3);
    topo_scheduler_stop_garden(&s);
    assert(topo_active_detune_cents(&s, TOPO_PART_SHIMMER) == 0);
    assert(fabsf(cents_to_ratio(0) - 1.0f) < 1e-6f);

    /* 9. Quarter-note loop: SHIMMER's 13 steps are 10.833 s; it wraps (and shifts) at the 13th step's start */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_zero);
    topo_scheduler_set_key_state(&s, true, true, 0u);
    assert(topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS) == 0);   /* hold latched 20 s: the garden starts */
    assert(s.garden_active);
    size_t n = topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);     /* step 0 of every part */
    assert(count_note(g_ev, n, TOPO_PART_SHIMMER, 64u) == 1u);             /* E4 at step 0, PROB 80, roll 0 */
    assert(count_note(g_ev, n, TOPO_PART_LOW_ANCHOR, 36u) == 1u);          /* C2, always */
    assert(count_note(g_ev, n, TOPO_PART_KALIMBA, 72u) == 1u);             /* C5 at step 0 */
    assert(s.parts[TOPO_PART_SHIMMER].epoch == 0u);

    topo_scheduler_tick(&s, 30833u, g_ev, TOPO_MAX_EVENTS);                /* 12 steps after step 0 */
    assert(s.parts[TOPO_PART_SHIMMER].epoch == 0u);
    assert(s.parts[TOPO_PART_SHIMMER].step_pos == 0u);                     /* step 0 of loop 2 pending, not yet */

    topo_scheduler_tick(&s, 30834u, g_ev, TOPO_MAX_EVENTS);                /* loop 2's top: the PROBs shift */
    assert(s.parts[TOPO_PART_SHIMMER].epoch == 1u);

    /* 10. KALIMBA's 17 eighth steps are 7.083 s */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_zero);
    topo_scheduler_set_key_state(&s, true, true, 0u);
    topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);
    topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);
    topo_scheduler_tick(&s, 27083u, g_ev, TOPO_MAX_EVENTS);
    assert(s.parts[TOPO_PART_KALIMBA].epoch == 0u);
    assert(s.parts[TOPO_PART_KALIMBA].step_pos == 0u);
    topo_scheduler_tick(&s, 27084u, g_ev, TOPO_MAX_EVENTS);
    assert(s.parts[TOPO_PART_KALIMBA].epoch == 1u);

    /* 11. Ratchets come out as events: SHIMMER's A4 at step 9 with 3 hits, KALIMBA's G5 at step 3 with 2 hits */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_zero);
    topo_scheduler_set_key_state(&s, true, true, 0u);
    topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);
    topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);
    n = topo_scheduler_tick(&s, 28334u, g_ev, TOPO_MAX_EVENTS);           /* SHIMMER steps 1..10, KALIMBA 1..20 */
    const topo_event_t *a4 = find_note(g_ev, n, 69u);
    const topo_event_t *g5 = find_note(g_ev, n, 79u);
    assert(a4 && a4->hits == 3u && a4->part == TOPO_PART_SHIMMER);
    assert(g5 && g5->hits == 2u && g5->part == TOPO_PART_KALIMBA);

    /* 12. PROB rolls decide whether a note plays: a roll of 99 leaves out every note below 99, not LOW ANCHOR's always */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_high);
    topo_scheduler_set_key_state(&s, true, true, 0u);
    topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);
    n = topo_scheduler_tick(&s, 20000u, g_ev, TOPO_MAX_EVENTS);
    assert(count_note(g_ev, n, TOPO_PART_SHIMMER, 64u) == 0u);             /* PROB 80: left out */
    assert(count_note(g_ev, n, TOPO_PART_LOW_ANCHOR, 36u) == 1u);          /* always: plays */

    /* 13. Pool: 352 KB fits with 8 KB left; one more byte breaks the reserve */
    static uint8_t backing[360u * 1024u];
    topo_pool_allocator_t pool;
    topo_pool_init(&pool, backing, sizeof(backing));
    assert(topo_pool_alloc(&pool, 352u * 1024u, 16u) != NULL);
    assert(topo_pool_alloc(&pool, 1u, 16u) == NULL);
    assert(topo_pool_reserve_ok(&pool));

    printf("test_topo_standalone_core: PASS\n");
    return 0;
}
