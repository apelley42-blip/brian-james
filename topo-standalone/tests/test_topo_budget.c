#include "topo_standalone_core.h"
#include <assert.h>
#include <stdio.h>

static uint32_t rng_zero(void) { return 0u; }
static topo_event_t g_ev[TOPO_MAX_EVENTS];

int main(void) {
    /* Run a full garden for 60 s with every roll at 0 (every note plays) and count notes per part. */
    topo_scheduler_t s;
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_zero);
    topo_scheduler_start_garden(&s, 0u);

    unsigned counts[TOPO_PART_COUNT] = {0};
    for (uint32_t t = 0; t <= 60000u; t += 10u) {
        size_t n = topo_scheduler_tick(&s, t, g_ev, TOPO_MAX_EVENTS);
        for (size_t i = 0; i < n; ++i)
            counts[g_ev[i].part]++;
    }

    /* Every part stays within its notes-per-minute budget, and STRINGS and GLITCH play at all. */
    for (int p = TOPO_PART_SHIMMER; p < TOPO_PART_COUNT; ++p) {
        const topo_part_budget_t *b = topo_part_budget((topo_garden_part_id_t)p);
        assert(b != NULL);
        assert(counts[p] <= b->max_notes_per_min);
        printf("part %d: %u notes in 60 s (budget %u, voices %u)\n", p, counts[p], b->max_notes_per_min, b->max_voices);
    }
    assert(counts[TOPO_PART_STRINGS] > 0u);
    assert(counts[TOPO_PART_GLITCH] > 0u);
    assert(topo_part_budget(TOPO_PART_COUNT) == NULL);

    printf("test_topo_budget: PASS\n");
    return 0;
}
