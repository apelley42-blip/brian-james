/* Host tests for the lead loop: it gives back exactly the notes played, at their times, and nothing else. */
#include <assert.h>
#include <stdio.h>
#include "topo_loop.h"

static topo_loop_t l;
static topo_lead_t live;
static void run(int ms, uint8_t note, bool gate) { while (ms--) topo_loop_tick(&l, &live, note, gate); }

int main(void) {
    topo_loop_init(&l, 44100.0f);
    topo_lead_init(&live, 44100.0f);
    topo_lead_set_shape(&live, TOPO_LEAD_SAW);
    l.req_play = 1; run(10, 0, false);
    assert(l.state == TOPO_LOOP_EMPTY);                          /* nothing to play yet */
    l.req_rec = 1; run(500, 0, false);
    assert(l.state == TOPO_LOOP_ARMED);                          /* waits for a note */
    run(100, 60, true); run(50, 60, false); run(200, 67, true); run(100, 72, true); run(50, 72, false);
    assert(l.state == TOPO_LOOP_REC && l.n == 5);
    l.req_rec = 1; run(1, 0, false);
    assert(l.state == TOPO_LOOP_PLAY && l.len == 500 && l.voice.shape == TOPO_LEAD_SAW);
    for (int pass = 0; pass < 3; pass++) {                       /* ms 0 has already been played on the first pass */
        for (int ms = pass ? 0 : 1; ms < 500; ms++) {
            run(1, 0, false);
            int want = ms < 100 ? 60 : ms < 150 ? 0 : ms < 350 ? 67 : ms < 450 ? 72 : 0;
            if (ms == 499) want = 0;
            assert(l.voice.gate == (want != 0) && (!want || l.voice.note == want));
        }
    }
    assert(l.passes == 3);
    run(100, 50, true);                                          /* playing over it does not change it */
    assert(l.n == 5 && l.len == 500);
    l.req_play = 1; run(1, 0, false);
    assert(l.state == TOPO_LOOP_STOPPED && !l.voice.gate);
    l.req_play = 1; run(1, 0, false);
    assert(l.state == TOPO_LOOP_PLAY && l.passes == 0);
    l.req_rec = 1; run(1, 0, false); l.req_rec = 1; run(1, 0, false);
    assert(l.state == TOPO_LOOP_STOPPED && l.n == 5);            /* arming and thinking better of it keeps the old one */
    /* a take that is never closed stops by itself at a minute */
    l.req_rec = 1; run(1, 0, false); run(10, 60, true); run(60000, 60, false);
    assert(l.state == TOPO_LOOP_PLAY && l.len == TOPO_LOOP_MAX_MS);
    printf("test_topo_loop: PASS\n");
    return 0;
}
