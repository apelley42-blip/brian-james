#include "topo_reverb.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static topo_reverb_t r;
static int32_t in[8192], out[8192];

static void clear_io(void) {
    for (int i = 0; i < 8192; ++i) { in[i] = 0; out[i] = 0; }
}

static long energy(const int32_t *x, int a, int b) {
    long e = 0;
    for (int i = a; i < b; ++i) e += labs((long)x[i]);
    return e;
}

int main(void) {
    /* 1. A ROOM impulse rings. */
    topo_reverb_init(&r, TOPO_REVERB_ROOM);
    clear_io();
    in[0] = 30000;
    topo_reverb_process(&r, in, out, 8192, 64, 64, 2580, 0);
    assert(energy(out, 1100, 3000) > 0);

    /* 2. Switch to SPRING: the buffer is cleared, so no ROOM tail reaches the spring. */
    topo_reverb_set_model(&r, TOPO_REVERB_SPRING);
    clear_io();
    topo_reverb_process(&r, in, out, 8192, 64, 64, 2580, 0);   /* silent input */
    assert(energy(out, 0, 8192) == 0);

    /* 3. Switch back to ROOM: starts from silence too. */
    topo_reverb_set_model(&r, TOPO_REVERB_ROOM);
    clear_io();
    topo_reverb_process(&r, in, out, 8192, 64, 64, 2580, 0);
    assert(energy(out, 0, 8192) == 0);

    /* 4. Same model again does nothing: a ring in progress is not cleared. */
    topo_reverb_init(&r, TOPO_REVERB_ROOM);
    clear_io();
    in[0] = 30000;
    topo_reverb_process(&r, in, out, 4096, 64, 64, 2580, 0);
    topo_reverb_set_model(&r, TOPO_REVERB_ROOM);
    clear_io();
    topo_reverb_process(&r, in, out, 4096, 64, 64, 2580, 0);
    assert(energy(out, 1100, 3000) > 0);   /* the ring carried on */

    printf("shared reverb buffer: %u samples (%u bytes)\n",
           (unsigned)TOPO_REVERB_SHARED_SAMPLES, (unsigned)sizeof r.shared);
    printf("test_topo_reverb: PASS\n");
    return 0;
}
