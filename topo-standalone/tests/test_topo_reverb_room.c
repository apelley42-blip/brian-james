#include "topo_reverb_room.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static topo_reverb_room_t r;
static int16_t rbuf[TOPO_ROOM_BUFFER_SAMPLES];

int main(void) {
    /* 1. Silence in, silence out. */
    topo_reverb_room_init(&r, rbuf);
    static int32_t in[16384], out[16384];
    for (int i = 0; i < 16384; ++i) { in[i] = 0; out[i] = 0; }
    topo_reverb_room_process(&r, in, out, 16384, 25000, 16000, 2580, 0);
    for (int i = 0; i < 16384; ++i) assert(out[i] == 0);

    /* 2. An impulse rings, then decays (energy in the last quarter is less than the first). */
    topo_reverb_room_init(&r, rbuf);
    for (int i = 0; i < 16384; ++i) { in[i] = 0; out[i] = 0; }
    in[0] = 30000;
    topo_reverb_room_process(&r, in, out, 16384, 25000, 16000, 2580, 0);
    long early = 0, late = 0;
    for (int i = 1100; i < 3148; ++i) early += labs((long)out[i]);     /* the combs' first echoes */
    for (int i = 14336; i < 16384; ++i) late += labs((long)out[i]);    /* much later */
    assert(early > 0);
    assert(late < early);

    /* 3. Stays within 32-bit output bounds and never explodes at the highest size. */
    topo_reverb_room_init(&r, rbuf);
    for (int blk = 0; blk < 20; ++blk) {
        for (int i = 0; i < 4096; ++i) { in[i] = (blk == 0 && i < 64) ? 30000 : 0; out[i] = 0; }
        topo_reverb_room_process(&r, in, out, 4096, 32000, 0, 2580, 0);
        for (int i = 0; i < 4096; ++i) assert(out[i] < 1000000 && out[i] > -1000000);
    }

    /* 4. Buffer fits in the standalone's pool budget (bytes, with the 8 KB reserve in mind). */
    printf("room buffer: %u bytes\n", (unsigned)sizeof rbuf);
    assert(sizeof rbuf < 32768u);

    printf("test_topo_reverb_room: PASS\n");
    return 0;
}
