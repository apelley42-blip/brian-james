#include "topo_engine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t no_rng(void) { return 0u; }

int main(void) {
    static topo_engine_t e;
    topo_engine_init(&e, no_rng);
    topo_keys_press(&e.keys, 53);
    topo_keys_press(&e.keys, 60);
    topo_keys_set_hold(&e.keys, true);
    static int32_t out[2 * 4410];
    topo_engine_render_i24(&e, out, 4410);           /* 0.1 s: the drone is up, the garden is not yet */
    int32_t peak = 0;
    for (uint32_t i = 0; i < 2 * 4410u; ++i) {
        assert(out[i] >= -8388607 && out[i] <= 8388607);   /* 24-bit range */
        if (abs(out[i]) > peak) peak = abs(out[i]);
    }
    assert(peak > 0);                                  /* the drone sounds */
    assert(!e.sched.garden_active);
    /* the clock: 0.1 s is 100 ms ticks */
    assert(e.ms == 100u || e.ms == 101u);
    printf("test_topo_engine: PASS\n");
    return 0;
}
