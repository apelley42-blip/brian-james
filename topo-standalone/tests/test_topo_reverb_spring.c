#include "topo_reverb_spring.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static int16_t loop[TOPO_SPRING_LOOP_SAMPLES];
static topo_reverb_spring_t s;
static int32_t in[16384], out[16384];

int main(void) {
    /* 1. Silence in, silence out. */
    topo_reverb_spring_init(&s, loop);
    for (int i = 0; i < 16384; ++i) { in[i] = 0; out[i] = 0; }
    topo_reverb_spring_process(&s, loop, in, out, 16384, 64, 64, 2580, 0);
    for (int i = 0; i < 16384; ++i) assert(out[i] == 0);

    /* 2. An impulse comes back after the tank's pre-delay (15 .. 30 ms, so ~660 .. 1320 samples at 44.1 kHz),
     *    and the far energy decays. */
    topo_reverb_spring_init(&s, loop);
    for (int i = 0; i < 16384; ++i) { in[i] = 0; out[i] = 0; }
    in[0] = 30000;
    topo_reverb_spring_process(&s, loop, in, out, 16384, 64, 64, 2580, 0);
    long pre = 0, early = 0, late = 0;
    for (int i = 0; i < 500; ++i) pre += labs((long)out[i]);
    for (int i = 600; i < 1400; ++i) early += labs((long)out[i]);
    for (int i = 14000; i < 16384; ++i) late += labs((long)out[i]);
    assert(pre == 0);            /* nothing before the pre-delay */
    assert(early > 0);           /* the first sound arrives in the window */
    assert(late < early);        /* and decays */

    /* 3. Bounded at the highest SIZE and lowest DAMP, over a long run. */
    topo_reverb_spring_init(&s, loop);
    for (int blk = 0; blk < 40; ++blk) {
        for (int i = 0; i < 4096; ++i) { in[i] = (blk == 0 && i < 64) ? 30000 : 0; out[i] = 0; }
        topo_reverb_spring_process(&s, loop, in, out, 4096, 127, 0, 2580, 0);
        for (int i = 0; i < 4096; ++i) assert(out[i] < 1000000 && out[i] > -1000000);
    }

    printf("spring loop: %u samples int16 (%u bytes)\n", (unsigned)TOPO_SPRING_LOOP_SAMPLES, (unsigned)sizeof loop);
    printf("test_topo_reverb_spring: PASS\n");
    return 0;
}
