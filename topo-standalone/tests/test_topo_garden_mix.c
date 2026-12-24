/* SPDX-License-Identifier: GPL-3.0-only */
/* Host tests for the garden mix: part mute, density, per-part level and wet send, and the FX chord. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "topo_engine.h"
#include "topo_fm1_controls.h"
#include "topo_voices.h"

static uint32_t rng_fn(void) { return 0u; }   /* every PROB roll is 0: a gated note plays if its chance is above 0 */

/* Runs the scheduler for ms milliseconds and counts the events for each part and for the hat (MIDI 42). */
static void run_counts(topo_scheduler_t *s, uint32_t ms, uint32_t per_part[TOPO_PART_COUNT], uint32_t *hats) {
    topo_event_t buf[64];
    for (uint32_t p = 0; p < TOPO_PART_COUNT; ++p)
        per_part[p] = 0u;
    *hats = 0u;
    for (uint32_t t = 0; t < ms; ++t) {
        size_t n = topo_scheduler_tick(s, t, buf, 64);
        for (size_t i = 0; i < n; ++i) {
            per_part[buf[i].part]++;
            if (buf[i].part == TOPO_PART_GLITCH && buf[i].midi_note == 42)
                (*hats)++;
        }
    }
}

int main(void) {
    static topo_scheduler_t s;
    uint32_t per[TOPO_PART_COUNT];
    uint32_t hats;

    /* 1. Mute: a muted part plays nothing, the others still play. */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_fn);
    s.part_on[TOPO_PART_SHIMMER] = false;
    topo_scheduler_start_garden(&s, 0u);
    run_counts(&s, 4000u, per, &hats);
    assert(per[TOPO_PART_SHIMMER] == 0u);
    assert(per[TOPO_PART_LOW_ANCHOR] > 0u);

    /* 2. Density: at 0 % the gated glitch hats (all have a chance below 100) never fire; at 100 % they do. */
    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_fn);
    s.part_density[TOPO_PART_GLITCH] = 0u;
    topo_scheduler_start_garden(&s, 0u);
    run_counts(&s, 4000u, per, &hats);
    assert(hats == 0u);

    topo_scheduler_init(&s);
    topo_scheduler_set_rng(&s, rng_fn);
    topo_scheduler_start_garden(&s, 0u);
    run_counts(&s, 4000u, per, &hats);
    assert(hats > 0u);

    /* 3. Level and wet at their defaults: the send equals the dry sum, so the sound is unchanged. */
    {
        static topo_voices_t vs;
        topo_voices_init(&vs, 44100.0f);
        topo_voices_event(&vs, 0, TOPO_PART_STRINGS, 57, 0, true);
        topo_voices_event(&vs, 1, TOPO_PART_KALIMBA, 72, 0, true);
        for (int i = 0; i < 2000; ++i) {
            float dry = topo_voices_sample(&vs);
            float send = topo_voices_send(&vs);
            assert(fabsf(dry - send) < 1e-6f);
        }
        /* 4. Wet at 0 for STRINGS: no send from strings, but the dry still has them. */
        topo_voices_init(&vs, 44100.0f);
        vs.wet[TOPO_PART_STRINGS] = 0.0f;
        topo_voices_event(&vs, 0, TOPO_PART_STRINGS, 57, 0, true);
        float dry_sum = 0.0f, send_sum = 0.0f;
        for (int i = 0; i < 2000; ++i) {
            dry_sum += fabsf(topo_voices_sample(&vs));
            send_sum += fabsf(topo_voices_send(&vs));
        }
        assert(send_sum < 1e-6f);
        assert(dry_sum > 0.1f);
    }

    /* 5. The FX chord edits the cursor part and does not toggle the reverb on release. */
    {
        static topo_engine_t e;
        static topo_fm1_controls_t c;
        int32_t enc[TOPO_FM1_ENC_COUNT] = {0};
        topo_engine_init(&e, rng_fn);
        topo_fm1_controls_init(&c);
        topo_fm1_octave = 0;

        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);        /* press FX */
        enc[TOPO_FM1_ENC_ALGO] = 1;
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);        /* ALGO: level of SHIMMER (cursor 0) */
        enc[TOPO_FM1_ENC_ALGO] = 0;
        assert(fabsf(e.voices.level[TOPO_PART_SHIMMER] - 1.05f) < 1e-5f);
        enc[TOPO_FM1_ENC_PRESET] = -2;
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);        /* PRESET: wet of SHIMMER down by 0.1 */
        enc[TOPO_FM1_ENC_PRESET] = 0;
        assert(fabsf(e.voices.wet[TOPO_PART_SHIMMER] - 0.9f) < 1e-5f);
        topo_fm1_controls_update(&e, &c, enc, 0);                           /* release FX: a chord was used */
        assert(e.reverb_on);

        /* SELECT with FX held moves the cursor to LOW ANCHOR; the reverb model is not changed */
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_SELECT] = 1;
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_SELECT] = 0;
        assert(c.cursor == 1u);
        assert(c.model == TOPO_REVERB_ROOM);
        topo_fm1_controls_update(&e, &c, enc, 0);

        /* K1 with FX held sets the density of the cursor part (LOW ANCHOR), not the drone knob */
        float knob0 = c.knob[0];
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_K1] = -4;
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_K1] = 0;
        assert(e.sched.part_density[TOPO_PART_LOW_ANCHOR] == 80u);
        assert(c.knob[0] == knob0);
        topo_fm1_controls_update(&e, &c, enc, 0);

        /* K2 and K3 with FX held toggle the clock swell and the loop randomness; both start on */
        assert(e.sched.density_swell && e.sched.density_random);
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_K2] = 1;
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_K2] = 0;
        assert(!e.sched.density_swell);
        enc[TOPO_FM1_ENC_K3] = -1;
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        enc[TOPO_FM1_ENC_K3] = 0;
        assert(!e.sched.density_random);
        topo_fm1_controls_update(&e, &c, enc, 0);

        /* keys: F3 (key 0) mutes SHIMMER only while FX is held, and a second press unmutes it */
        assert(e.sched.part_on[TOPO_PART_SHIMMER]);
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        topo_keys_press(&e.keys, 53);                                      /* F3 */
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        assert(!e.sched.part_on[TOPO_PART_SHIMMER]);
        topo_fm1_controls_update(&e, &c, enc, 1u << TOPO_FM1_BTN_FX);
        topo_fm1_controls_update(&e, &c, enc, 0);
        assert(e.reverb_on);
    }

    printf("test_topo_garden_mix: all checks passed\n");
    return 0;
}
