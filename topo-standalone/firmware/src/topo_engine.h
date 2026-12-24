/* SPDX-License-Identifier: GPL-3.0-only
 * The whole standalone signal chain: keys -> drone chord and the garden clock -> voices and drone -> ROOM,
 * plate and echo -> stereo out. The host renderer and the FM-1 audio callback both call topo_engine_render,
 * so what is heard on the host is what the device runs. */
#ifndef TOPO_ENGINE_H
#define TOPO_ENGINE_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_standalone_core.h"
#include "topo_voice_driver.h"
#include "topo_voices.h"
#include "topo_reverb.h"
#include "topo_echo.h"
#include "topo_drone.h"
#include "topo_keys.h"

#define TOPO_ENGINE_SR 44100.0f
/* 24-bit output at -6 dBFS, the same ceiling Topo uses (its Q15 mix << 7) */
#define TOPO_OUT_FULL_SCALE (8388607.0f * 0.5f)

typedef struct {
    topo_scheduler_t sched;
    topo_voice_driver_t drv;
    topo_voices_t voices;
    topo_reverb_t rev;
    topo_echo_t echo;
    topo_drone_t drone;
    topo_keys_t keys;
    uint32_t ms;                 /* the scheduler clock, in milliseconds */
    uint32_t next_tick_sample;   /* the sample at which the next millisecond tick runs */
    uint32_t sample_index;
    uint32_t (*rng)(void);       /* the PROB roll source */
    topo_event_t events[TOPO_MAX_EVENTS];
    topo_event_t kept[TOPO_MAX_EVENTS];
    bool reverb_on;             /* FX: the room and plate reverbs in the mix */
} topo_engine_t;

/* The MIDI note nearest to midi (within six semitones) whose pitch class is one of the n held chord notes. */
int topo_garden_follow_chord(int midi, const uint8_t *chord, uint8_t n);

/* Sets up every part. rng is the PROB roll source (NULL: every roll plays). */
void topo_engine_init(topo_engine_t *e, uint32_t (*rng)(void));
/* Interleaved stereo float frames, about -1..1. Advances the clock by frames. */
void topo_engine_render(topo_engine_t *e, float *lr, uint32_t frames);
/* The same, as 24-bit samples in an int32 (the FM-1 codec's format), scaled from the float output. */
void topo_engine_render_i24(topo_engine_t *e, int32_t *lr, uint32_t frames);

#endif
