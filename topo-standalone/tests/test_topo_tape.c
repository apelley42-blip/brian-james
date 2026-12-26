/* Host tests for the tape and dust stage, and for a silent instrument at rest. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "topo_engine.h"

static topo_tape_t t;
static topo_engine_t e;

int main(void) {
    /* both at 0: the sound comes back unchanged, two samples later */
    topo_tape_init(&t, 44100.0f);
    float hist[3] = {0};
    for (int i = 0; i < 5000; i++) {
        float x = 0.8f * sinf((float)i * 0.31f), l = x, r = -x;
        hist[2] = hist[1]; hist[1] = hist[0]; hist[0] = x;
        topo_tape_process(&t, &l, &r);
        assert(fabsf(l - hist[2]) < 1e-6f && fabsf(r + hist[2]) < 1e-6f);
    }
    /* sweeping the amount never clicks or runs away: no step larger than a clean sine's own */
    float prev = 0.0f, step = 0.0f;
    for (int i = 0; i < 44100 * 12; i++) {
        if (i % 22050 == 0) topo_tape_set_amount(&t, (i / 22050) & 1 ? 0.0f : 1.0f);
        float l = 0.5f * sinf((float)(i % 44100) * 6.2831853f * 441.0f / 44100.0f), r = l;
        topo_tape_process(&t, &l, &r);
        assert(fabsf(l) < 1.0f);
        if (i > 10 && fabsf(l - prev) > step) step = fabsf(l - prev);
        prev = l;
    }
    assert(step < 0.06f);
    /* dust alone is heard, and stays quiet */
    topo_tape_init(&t, 44100.0f);
    topo_tape_set_dust(&t, 1.0f);
    float pk = 0.0f;
    for (int i = 0; i < 44100 * 10; i++) {
        float l = 0.0f, r = 0.0f;
        topo_tape_process(&t, &l, &r);
        if (fabsf(l) > pk) pk = fabsf(l);
    }
    assert(pk > 0.05f && pk < 0.6f);
    /* at power-on, with nothing played, there is no noise (a fixed offset from the room's rounding is allowed) */
    static float b[2 * 441];
    topo_engine_init(&e, 0);
    float lo = 1.0f, hi = -1.0f;
    for (int i = 0; i < 800; i++) {
        topo_engine_render(&e, b, 441);
        if (i > 600) for (int j = 0; j < 441; j++) { if (b[2*j] < lo) lo = b[2*j]; if (b[2*j] > hi) hi = b[2*j]; }
    }
    assert(hi - lo < 1e-4f);
    printf("test_topo_tape: PASS\n");
    return 0;
}
