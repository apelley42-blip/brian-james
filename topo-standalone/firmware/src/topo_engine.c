/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_engine.h"
#include "fastmath.h"

#define ENGINE_SR_INT 44100u

static float clip1(float x) {
    return x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
}

void topo_engine_init(topo_engine_t *e, uint32_t (*rng)(void)) {
    topo_scheduler_init(&e->sched);
    topo_scheduler_set_rng(&e->sched, rng);
    topo_voice_driver_init(&e->drv);
    topo_voices_init(&e->voices, TOPO_ENGINE_SR);
    topo_reverb_init(&e->rev, TOPO_REVERB_ROOM);
    e->reverb_on = true;
    topo_echo_init(&e->echo);
    topo_echo_set_length_secs(&e->echo, 0.375f);
    topo_echo_set_feedback(&e->echo, 0.45f);
    topo_echo_set_head2(&e->echo, 0.75f);
    topo_drone_init(&e->drone, TOPO_ENGINE_SR, 72.0f);
    topo_drone_set_engine(&e->drone, TOPO_DRONE_PD_HYBRID);
    topo_drone_set_knobs(&e->drone, 0.25f, 0.72f, 0.38f, 0.60f);
    topo_keys_init(&e->keys);
    e->rng = rng;
    e->ms = 0u;
    e->next_tick_sample = 0u;
    e->sample_index = 0u;
}

int topo_garden_follow_chord(int midi, const uint8_t *chord, uint8_t n) {
    int best = midi;
    int best_abs = 1000;
    for (uint8_t i = 0; i < n; ++i) {
        /* the shortest signed step from midi to a note of this pitch class, in -5..6 semitones */
        int delta = (((int)chord[i] - midi) % 12 + 12) % 12;
        if (delta > 6)
            delta -= 12;
        int a = delta < 0 ? -delta : delta;
        if (a < best_abs) {
            best_abs = a;
            best = midi + delta;
        }
    }
    return best;
}

/* one millisecond of control: keys, the garden clock, the voice driver */
static void control_tick(topo_engine_t *e) {
    topo_scheduler_set_key_state(&e->sched, e->keys.hold_latched, topo_keys_any_held(&e->keys), e->ms);
    topo_keys_sync_drone(&e->keys, &e->drone);
    size_t n = topo_scheduler_tick(&e->sched, e->ms, e->events, TOPO_MAX_EVENTS);
    size_t kn = 0;
    for (size_t i = 0; i < n; ++i) {
        topo_garden_part_id_t p = e->events[i].part;
        if (p == TOPO_PART_GLITCH || p == TOPO_PART_STRINGS || p == TOPO_PART_SHIMMER ||
            p == TOPO_PART_LOW_ANCHOR || p == TOPO_PART_KALIMBA)
            e->kept[kn++] = e->events[i];
    }
    /* the pitched parts follow the held chord: each note moves to the nearest held note's pitch class, keeping
     * its octave. With no keys held the tables play as written. GLITCH is a kit, so it is never moved. */
    if (topo_keys_any_held(&e->keys)) {
        uint8_t chord[TOPO_KEYS_MAX_CHORD];
        uint8_t cn = topo_keys_chord(&e->keys, chord);
        for (size_t i = 0; i < kn; ++i) {
            if (e->kept[i].part == TOPO_PART_GLITCH)
                continue;
            int m = topo_garden_follow_chord(e->kept[i].midi_note, chord, cn);
            e->kept[i].midi_note = (uint8_t)(m < 0 ? 0 : (m > 127 ? 127 : m));
        }
    }
    topo_voice_driver_feed(&e->drv, e->kept, kn, e->ms);
    topo_voice_driver_tick(&e->drv, e->ms, &e->voices, topo_voices_event);
}

void topo_engine_render(topo_engine_t *e, float *lr, uint32_t frames) {
    for (uint32_t f = 0; f < frames; ++f) {
        if (e->sample_index == e->next_tick_sample) {
            control_tick(e);
            e->ms++;
            e->next_tick_sample = (uint32_t)((uint64_t)e->ms * ENGINE_SR_INT / 1000u);
        }
        float dl, dr;
        topo_drone_sample(&e->drone, &dl, &dr);
        /* the dry mix takes each part's level; the room and echo take its wet send. At the defaults (1 and 1)
         * the two are the same signal, so the sound is unchanged. */
        float vd = topo_voices_sample(&e->voices);
        float vw = topo_voices_send(&e->voices);
        float dry = vd + 0.25f * (dl + dr);
        float send = vw + 0.25f * (dl + dr);
        int32_t rin = (int32_t)(send * 8000.0f), rout = 0;
        topo_reverb_process(&e->rev, &rin, &rout, 1, 64, 64, 2580, 0);
        float room = e->reverb_on ? (float)rout / 8000.0f : 0.0f;
        const float pl = 0.0f, pr = 0.0f;   /* no plate in this build (its 72 KB of RAM) */
        float el, er, xl, xr;
        const float hg[4] = {1.0f, 1.0f, 0.5f, 0.5f};
        topo_echo_tick(&e->echo, send * 0.5f, hg, 0.25f, 0.001f, &el, &er, &xl, &xr);
        lr[2 * f] = clip1(dry * 0.7f + room * 0.5f + pl * 0.25f + el * 0.3f + xl * 0.2f);
        lr[2 * f + 1] = clip1(dry * 0.7f + room * 0.5f + pr * 0.25f + er * 0.3f + xr * 0.2f);
        e->sample_index++;
    }
}

void topo_engine_render_i24(topo_engine_t *e, int32_t *lr, uint32_t frames) {
    float buf[2 * 256];
    while (frames) {
        uint32_t n = frames > 256u ? 256u : frames;
        topo_engine_render(e, buf, n);
        for (uint32_t i = 0; i < 2u * n; ++i)
            lr[i] = (int32_t)(buf[i] * TOPO_OUT_FULL_SCALE);
        lr += 2u * n;
        frames -= n;
    }
}
