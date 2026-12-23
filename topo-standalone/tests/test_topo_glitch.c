#include "topo_standalone_core.h"
#include <assert.h>
#include <stdio.h>

static uint32_t rng_zero(void) { return 0u; }   /* every PROB roll is 0: every note plays */
static uint32_t rng_high(void) { return 99u; }  /* every PROB roll is 99: notes with CHANCE below 100 are dropped */
static topo_event_t g_ev[TOPO_MAX_EVENTS];

static size_t count_glitch(const topo_event_t *ev, size_t n, uint8_t midi) {
    size_t c = 0;
    for (size_t i = 0; i < n; ++i)
        if (ev[i].part == TOPO_PART_GLITCH && ev[i].midi_note == midi)
            c++;
    return c;
}

int main(void) {
    topo_scheduler_t s;

    /* 1. The always-kick fires on step 0 even when every roll is 99. */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_high);
    topo_scheduler_start_garden(&s, 0u);
    size_t n = topo_scheduler_tick(&s, 250u, g_ev, TOPO_MAX_EVENTS);
    assert(count_glitch(g_ev, n, 36u) == 1u);
    assert(count_glitch(g_ev, n, 38u) == 0u);         /* the snare is on step 4 */

    /* 2. The loop wraps at 16 steps (16 x 208.333 ms = 3333 ms) and the PROB epoch moves on. */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_zero);
    topo_scheduler_start_garden(&s, 0u);
    topo_scheduler_tick(&s, 3340u, g_ev, TOPO_MAX_EVENTS);
    assert(s.parts[TOPO_PART_GLITCH].epoch == 1u);
    assert(s.parts[TOPO_PART_GLITCH].step_pos < 16u);

    /* 3. The fill on step 14 with 4 ratchet hits comes through as one event with hits == 4. */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_zero);
    topo_scheduler_start_garden(&s, 0u);
    n = topo_scheduler_tick(&s, 2950u, g_ev, TOPO_MAX_EVENTS);   /* step 14 is at 2916 ms */
    int found = 0;
    for (size_t i = 0; i < n; ++i)
        if (g_ev[i].part == TOPO_PART_GLITCH && g_ev[i].midi_note == 42u && g_ev[i].hits == 4u)
            found = 1;
    assert(found);

    printf("test_topo_glitch: PASS\n");
    return 0;
}
