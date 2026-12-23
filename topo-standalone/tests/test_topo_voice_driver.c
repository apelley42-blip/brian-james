#include "topo_voice_driver.h"
#include <assert.h>
#include <stdio.h>

/* Records every voice change so the tests can check timing and counts. */
typedef struct {
    int ons, offs, active, peak;
    uint32_t last_on_ms[TOPO_VOICE_SLOTS];
    uint8_t last_midi[TOPO_VOICE_SLOTS];
    topo_garden_part_id_t last_part[TOPO_VOICE_SLOTS];
    uint32_t now;
    int ons_at_now;
} rec_t;

static void record(void *ctx, uint8_t slot, topo_garden_part_id_t part, uint8_t midi, int16_t detune, bool on) {
    rec_t *r = (rec_t *)ctx;
    (void)detune;
    if (on) {
        r->ons++;
        r->active++;
        if (r->active > r->peak) r->peak = r->active;
        r->last_on_ms[slot] = r->now;
        r->last_midi[slot] = midi;
        r->last_part[slot] = part;
    } else {
        r->offs++;
        r->active--;
    }
}

static uint32_t rng_zero(void) { return 0u; }

static topo_event_t ev(uint8_t midi, uint8_t steps, uint8_t hits, uint32_t step_us) {
    topo_event_t e = { .part = TOPO_PART_SHIMMER, .midi_note = midi, .steps = steps,
                       .hits = hits, .detune_cents = 0, .step_us = step_us };
    return e;
}

static void run_to(topo_voice_driver_t *d, rec_t *r, uint32_t t) {
    r->now = t;
    topo_voice_driver_tick(d, t, r, record);
}

int main(void) {
    topo_voice_driver_t d;
    rec_t r = {0};

    /* 1. A single note sounds for its full length: 4 quarters at 72 BPM = 3333 ms */
    topo_voice_driver_init(&d);
    topo_event_t e1 = ev(64u, 4u, 1u, 833333u);
    topo_voice_driver_feed(&d, &e1, 1u, 1000u);
    run_to(&d, &r, 1000u);
    assert(r.ons == 1 && r.offs == 0);
    run_to(&d, &r, 4332u);
    assert(r.offs == 0);
    run_to(&d, &r, 4333u);
    assert(r.offs == 1 && r.active == 0);

    /* 2. A ratchet of 3 hits, one quarter: hits at 0, 277 and 555 ms; each gated to 75% of its slice */
    topo_voice_driver_init(&d);
    r = (rec_t){0};
    topo_event_t e2 = ev(69u, 1u, 3u, 833333u);
    topo_voice_driver_feed(&d, &e2, 1u, 0u);
    run_to(&d, &r, 0u);
    assert(r.ons == 1);
    run_to(&d, &r, 276u);
    assert(r.ons == 1);
    run_to(&d, &r, 277u);
    assert(r.ons == 2);
    run_to(&d, &r, 555u);
    assert(r.ons == 3);
    run_to(&d, &r, 2000u);
    assert(r.ons == 3 && r.offs == 3 && r.active == 0);

    /* 3. The ninth note at once is dropped: the driver holds 8 voices */
    topo_voice_driver_init(&d);
    r = (rec_t){0};
    for (int i = 0; i < 9; ++i) {
        topo_event_t e = ev((uint8_t)(60 + i), 4u, 1u, 833333u);
        topo_voice_driver_feed(&d, &e, 1u, 0u);
    }
    run_to(&d, &r, 0u);
    assert(r.ons == 8 && r.peak == 8);
    assert(d.dropped == 1u);

    /* 4. stop_all releases every voice and empties the queue */
    r = (rec_t){0};
    topo_event_t e4 = ev(72u, 16u, 1u, 833333u);
    topo_voice_driver_init(&d);
    topo_voice_driver_feed(&d, &e4, 1u, 0u);
    run_to(&d, &r, 0u);
    assert(r.active == 1);
    r.now = 100u;
    topo_voice_driver_stop_all(&d, &r, record);
    assert(r.active == 0);
    assert(topo_voice_driver_active(&d) == 0u);
    run_to(&d, &r, 99999u);
    assert(r.ons == 1);   /* nothing queued survives the stop */

    /* 5. The garden end to end: scheduler -> driver, 60 s with every roll at 0 */
    {
        topo_scheduler_t s;
        topo_scheduler_init(&s);
        topo_scheduler_set_rng(&s, rng_zero);
        topo_voice_driver_init(&d);
        r = (rec_t){0};
        static topo_event_t evs[TOPO_MAX_EVENTS];

        topo_scheduler_set_key_state(&s, true, true, 0u);
        topo_scheduler_start_garden(&s, 20000u);
        for (uint32_t t = 20000u; t <= 80000u; t += 1u) {
            r.now = t;
            size_t n = topo_scheduler_tick(&s, t, evs, TOPO_MAX_EVENTS);
            topo_voice_driver_feed(&d, evs, n, t);
            topo_voice_driver_tick(&d, t, &r, record);
            assert(r.active >= 0 && r.active <= (int)TOPO_VOICE_SLOTS);
        }
        assert(r.ons > 0);
        assert(r.peak <= (int)TOPO_VOICE_SLOTS);
        assert(d.dropped == 0u);   /* the garden's density fits in 8 voices */

        /* releasing hold stops the garden and silences everything */
        topo_scheduler_set_key_state(&s, false, false, 80001u);
        topo_voice_driver_stop_all(&d, &r, record);
        assert(r.active == 0);
        assert(!s.garden_active);
        printf("garden 60 s: %d notes, peak %d voices, %u dropped\n", r.ons, r.peak, d.dropped);
    }

    printf("test_topo_voice_driver: PASS\n");
    return 0;
}
