/* Host tests for FREEZE: the wash stays, at its loudness, for minutes, whichever reverb is chosen, and then lets go. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "topo_engine.h"

static topo_engine_t e;
static float b[2 * 441];
static float peak;
static float level(float s) {
    double q = 0; int n = (int)(s * 100.0f);
    for (int i = 0; i < n; i++) {
        topo_engine_render(&e, b, 441);
        for (int j = 0; j < 882; j++) { q += b[j] * b[j]; if (fabsf(b[j]) > peak) peak = fabsf(b[j]); }
    }
    return 10.0f * log10f((float)(q / (n * 882.0)) + 1e-12f);
}

int main(void) {
    for (int m = 0; m < 3; m++) {
        topo_engine_init(&e, 0);
        topo_reverb_set_model(&e.rev, (topo_reverb_model_t)m);
        topo_tape_set_amount(&e.tape, 0.0f);
        topo_echo_set_feedback(&e.echo, 0.0f);
        topo_keys_press(&e.keys, 53); topo_keys_press(&e.keys, 60); topo_keys_press(&e.keys, 64);
        level(3.0f);
        topo_reverb_freeze(&e.rev, true);
        level(2.0f);
        assert(e.rev.frz == TOPO_FREEZE_HELD && e.rev.model != TOPO_REVERB_PLATE);
        topo_keys_release(&e.keys, 53); topo_keys_release(&e.keys, 60); topo_keys_release(&e.keys, 64);
        level(10.0f);
        float first = level(10.0f), last;
        level(170.0f);
        last = level(10.0f);
        printf("model %d: wash %.1f dB, three minutes on %.1f dB, peak %.2f\n", m, first, last, peak);
        assert(first > -45.0f && fabsf(last - first) < 3.0f && peak < 1.0f);
        topo_reverb_set_model(&e.rev, TOPO_REVERB_PLATE);         /* choosing PLATE meanwhile does not break it */
        assert(e.rev.model == TOPO_REVERB_ROOM);
        assert(fabsf(level(3.0f) - last) < 3.0f);
        topo_reverb_freeze(&e.rev, false);
        assert(e.rev.model == TOPO_REVERB_PLATE);
        level(9.0f);
        assert(level(1.0f) < -60.0f);
    }
    /* freezing silence, and quickly on and off, is harmless */
    topo_engine_init(&e, 0);
    for (int i = 0; i < 20; i++) { topo_reverb_freeze(&e.rev, i & 1); level(0.1f * (float)(i % 7)); }
    topo_reverb_freeze(&e.rev, true); level(30.0f);
    assert(level(1.0f) < -50.0f);
    printf("test_topo_freeze: PASS\n");
    return 0;
}
