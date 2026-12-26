/* Host tests for the lead loops: they give back exactly the notes played, at their times, each at its own length. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "topo_loop.h"

static topo_loop_t l;
static topo_lead_t live;
static void run(int ms, uint8_t note, bool gate) { while (ms--) topo_loop_tick(&l, &live, note, gate); }
static void rec(void) { l.req_rec = 1; run(1, 0, false); }
static int sounding(int i) { return l.layer[i].voice.gate ? l.layer[i].voice.note : 0; }
static int phrase(int ms) { return ms < 100 ? 60 : ms < 150 ? 0 : ms < 350 ? 67 : ms < 450 ? 72 : 0; }

int main(void) {
    topo_loop_init(&l, 44100.0f);
    topo_lead_init(&live, 44100.0f);
    topo_lead_set_shape(&live, TOPO_LEAD_SAW);
    l.req_play = 1; run(10, 0, false);
    assert(topo_loop_state(&l) == TOPO_LOOP_EMPTY && topo_loop_silent(&l));
    l.req_rec = 1; run(500, 0, false);
    assert(topo_loop_state(&l) == TOPO_LOOP_ARMED);              /* waits for a note */
    for (int ms = 0; ms < 500; ms++) run(1, (uint8_t)phrase(ms), phrase(ms) != 0);
    assert(topo_loop_state(&l) == TOPO_LOOP_REC);
    rec();
    assert(topo_loop_state(&l) == TOPO_LOOP_PLAY && l.used == 1 && l.layer[0].len == 500 && l.layer[0].voice.shape == TOPO_LEAD_SAW);
    /* that tick sounded ms 0 */
    for (int ms = 1; ms < 1500; ms++) { run(1, 0, false); assert(sounding(0) == phrase(ms % 500)); }
    assert(l.layer[0].passes == 2);

    /* a second loop of another length, recorded while the first plays on */
    rec();
    run(200, 48, true); run(100, 48, false);
    assert(topo_loop_state(&l) == TOPO_LOOP_REC && l.run == 1);
    rec();
    assert(l.used == 2 && l.layer[1].len == 300);
    int p0 = (int)l.layer[0].pos;
    for (int ms = 1; ms < 3000; ms++) {
        run(1, 0, false);
        assert(sounding(0) == phrase((p0 + ms) % 500) && sounding(1) == (ms % 300 < 200 ? 48 : 0));
    }

    /* half speed: the same notes for twice as long, an octave down; the tape glides there */
    l.wear = 0.0f;
    l.half = true; run(1000, 0, false);
    assert(fabsf(l.rate - 0.5f) < 1e-6f && fabsf(l.layer[0].voice.bend - 0.5f) < 1e-4f);
    { int on = 0; for (int i = 0; i < 6000; i++) { run(1, 0, false); on += sounding(1) != 0; } assert(on > 3950 && on < 4050); }
    l.half = false;

    /* reverse: from a fresh start the phrase comes from its end */
    l.reverse = true;
    l.req_play = 1; run(1200, 0, false);
    assert(topo_loop_state(&l) == TOPO_LOOP_STOPPED && !sounding(0) && !sounding(1));       /* slowed to a stop */
    l.req_play = 1; run(1, 0, false);
    { int seen[3] = {0}, n = 0, last = 0;
      for (int i = 0; i < 480; i++) { run(1, 0, false); int s = sounding(0); if (s && s != last && n < 3) seen[n++] = s; last = s; }
      assert(n == 3 && seen[0] == 72 && seen[1] == 67 && seen[2] == 60); }
    l.reverse = false; run(1000, 0, false);
    assert(l.rate == 1.0f);

    /* three at most; the newest can be taken away */
    rec(); run(100, 55, true); run(1, 55, false); rec();
    assert(l.used == 3 && !l.full);
    rec();
    assert(l.used == 3 && !l.take && l.full);
    l.req_undo = 1; run(1, 0, false);
    assert(l.used == 2 && !sounding(2));
    rec(); rec();                                                /* armed, then never mind */
    assert(l.used == 2 && !l.take && l.run == 1);
    l.req_undo = 1; run(1, 0, false); l.req_undo = 1; run(1, 0, false);
    assert(topo_loop_state(&l) == TOPO_LOOP_EMPTY && !l.run);

    /* a take that is never closed stops by itself at a minute */
    rec(); run(10, 60, true); run(60000, 60, false);
    assert(topo_loop_state(&l) == TOPO_LOOP_PLAY && l.layer[0].len == TOPO_LOOP_MAX_MS);
    printf("test_topo_loop: PASS\n");
    return 0;
}
