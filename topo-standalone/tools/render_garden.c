/* SPDX-License-Identifier: GPL-3.0-only
 * Renders the garden (GLITCH and STRINGS parts) through the voices, ROOM, the plate and the echo into a stereo WAV
 * (44.1 kHz, 16-bit). Usage: render_garden out.wav [seconds]. Host only: it proves the chain makes sound. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "topo_standalone_core.h"
#include "topo_voice_driver.h"
#include "topo_voices.h"
#include "topo_reverb.h"
#include "topo_reverb_plate.h"
#include "topo_echo.h"
#include "topo_drone.h"
#include "topo_keys.h"

#define SR 44100.0f

static uint32_t rng_state = 0x9E3779B9u;
static uint32_t rng_next(void) {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5;
    return rng_state;
}

static topo_scheduler_t sched;
static topo_voice_driver_t drv;
static topo_voices_t voices;
static topo_reverb_t rev;
static topo_reverb_plate_t plate;
static topo_echo_t echo;
static topo_drone_t drone;
static topo_keys_t keys;
static topo_event_t events[TOPO_MAX_EVENTS];
static topo_event_t kept[TOPO_MAX_EVENTS];

static void write_u32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc((v >> 24) & 255, f); }
static void write_u16(FILE *f, uint16_t v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }

static int16_t clip16(float x) {
    x = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
    return (int16_t)(x * 32000.0f);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: render_garden out.wav [seconds]\n"); return 1; }
    float seconds = argc > 2 ? (float)atof(argv[2]) : 30.0f;
    uint32_t total = (uint32_t)(seconds * SR);

    topo_scheduler_init(&sched);
    topo_scheduler_set_rng(&sched, rng_next);
    topo_voice_driver_init(&drv);
    topo_voices_init(&voices, SR);
    topo_reverb_init(&rev, TOPO_REVERB_ROOM);
    topo_reverb_plate_init(&plate);
    topo_reverb_plate_set_decay(&plate, 0.7f);
    topo_echo_init(&echo);
    topo_echo_set_length_secs(&echo, 0.375f);
    topo_echo_set_feedback(&echo, 0.45f);
    topo_echo_set_head2(&echo, 0.75f);
    const float hg[4] = {1.0f, 1.0f, 0.5f, 0.5f};

    /* the TOPO drone: its chord is whatever keys are held. The render holds F3 C4 E4 G4 from the start */
    topo_drone_init(&drone, SR, 72.0f);
    topo_drone_set_engine(&drone, TOPO_DRONE_PD_HYBRID);
    topo_drone_set_knobs(&drone, 0.25f, 0.72f, 0.38f, 0.60f);
    topo_keys_init(&keys);
    topo_keys_press(&keys, 53);
    topo_keys_press(&keys, 60);
    topo_keys_press(&keys, 64);
    topo_keys_press(&keys, 67);
    topo_keys_set_hold(&keys, true);   /* KEY HOLD: the garden starts after TOPO_GARDEN_START_MS */

    FILE *f = fopen(argv[1], "wb");
    if (!f) { perror("fopen"); return 1; }
    uint32_t data_bytes = total * 4u;
    fwrite("RIFF", 1, 4, f); write_u32(f, 36u + data_bytes); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); write_u32(f, 16u); write_u16(f, 1u); write_u16(f, 2u);
    write_u32(f, 44100u); write_u32(f, 44100u * 4u); write_u16(f, 4u); write_u16(f, 16u);
    fwrite("data", 1, 4, f); write_u32(f, data_bytes);

    uint32_t written = 0;
    for (uint32_t ms = 0; written < total; ++ms) {
        /* the scheduler and the driver run once a millisecond; the samples of that millisecond follow */
        topo_scheduler_set_key_state(&sched, keys.hold_latched, topo_keys_any_held(&keys), ms);
        topo_keys_sync_drone(&keys, &drone);
        size_t n = topo_scheduler_tick(&sched, ms, events, TOPO_MAX_EVENTS);
        size_t kn = 0;
        for (size_t i = 0; i < n; ++i)
            if (events[i].part == TOPO_PART_GLITCH || events[i].part == TOPO_PART_STRINGS ||
                events[i].part == TOPO_PART_SHIMMER || events[i].part == TOPO_PART_LOW_ANCHOR ||
                events[i].part == TOPO_PART_KALIMBA)
                kept[kn++] = events[i];
        topo_voice_driver_feed(&drv, kept, kn, ms);
        topo_voice_driver_tick(&drv, ms, &voices, topo_voices_event);
        topo_reverb_plate_set_decay(&plate, 0.7f);

        uint32_t next_ms_samples = (uint32_t)((ms + 1) * SR / 1000.0f);
        uint32_t this_ms = next_ms_samples - (uint32_t)(ms * SR / 1000.0f);
        for (uint32_t s = 0; s < this_ms && written < total; ++s) {
            float dl, dr;
            topo_drone_sample(&drone, &dl, &dr);
            float dry = topo_voices_sample(&voices) + 0.25f * (dl + dr);
            int32_t rin = (int32_t)(dry * 8000.0f), rout = 0;
            /* ROOM: its output adds to rout (int32, the room's level) */
            topo_reverb_process(&rev, &rin, &rout, 1, 64, 64, 2580, 0);
            float room = (float)rout / 8000.0f;
            float pl, pr;
            topo_reverb_plate_tick(&plate, dry * 0.4f, &pl, &pr);
            float el, er, xl, xr;
            topo_echo_tick(&echo, dry * 0.5f, hg, 0.25f, 0.001f, &el, &er, &xl, &xr);
            float left = dry * 0.7f + room * 0.5f + pl * 0.25f + el * 0.3f + xl * 0.2f;
            float right = dry * 0.7f + room * 0.5f + pr * 0.25f + er * 0.3f + xr * 0.2f;
            int16_t l = clip16(left), r = clip16(right);
            fputc(l & 255, f); fputc((l >> 8) & 255, f);
            fputc(r & 255, f); fputc((r >> 8) & 255, f);
            written++;
        }
    }
    fclose(f);
    printf("rendered %.1f s to %s, voices in use at end: %zu, dropped %u\n",
           seconds, argv[1], topo_voice_driver_active(&drv), (unsigned)drv.dropped);
    return 0;
}
