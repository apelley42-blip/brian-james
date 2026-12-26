/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone signal chain: keys -> drone chord -> drone and lead -> ROOM and echo -> tape and dust -> stereo out. The host renderer
 * and the FM-1 audio callback both call topo_engine_render, so what is heard on the host is what the device runs. */
#ifndef TOPO_ENGINE_H
#define TOPO_ENGINE_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_reverb.h"
#include "topo_echo.h"
#include "topo_drone.h"
#include "topo_keys.h"
#include "topo_lead.h"
#include "topo_tape.h"
#include "topo_loop.h"

#define TOPO_ENGINE_SR 44100.0f
/* 24-bit output at -6 dBFS, the same ceiling Topo uses (its Q15 mix << 7) */
#define TOPO_OUT_FULL_SCALE (8388607.0f * 0.5f)

typedef struct {
    topo_reverb_t rev;
    topo_echo_t echo;
    topo_drone_t drone;
    topo_keys_t keys;
    topo_lead_t lead;            /* the melody voice, played from the keys */
    topo_loop_t loop;            /* the lead phrase going round, on its own lead voice */
    float sweep_rate, sweep_depth, sweep_phase;   /* the pad's slow filter sweep: 0..1 each */
    float echo_time;             /* 0..1: 0.1 to 5.6 s */
    float balance;               /* 0 pad only .. 0.5 .. 1 lead only */
    float crush;                 /* 0..1: an old sampler on the pad and lead, before the reverb and echo */
    float crush_p, crush_pad, crush_lead;
    float sub;                   /* 0..1: a low sine under the chord's lowest note */
    float sub_f, sub_t, sub_e, sub_p;
    bool sub_on;
    float freeze_level;          /* 0..1 */
    float pad_g, lead_g;         /* the balance as gains, gliding */
    topo_tape_t tape;            /* the worn tape over the whole mix, and the hiss and crackle */
    uint32_t ms;                 /* the control clock, in milliseconds */
    uint32_t next_tick_sample;   /* the sample at which the next millisecond tick runs */
    uint32_t sample_index;
    uint32_t (*rng)(void);       /* kept for the app's seed; the drone needs no rolls */
    bool reverb_on;              /* FX: the room reverb in the mix */
} topo_engine_t;

/* Sets up the drone, reverb and echo. rng may be NULL. */
void topo_engine_init(topo_engine_t *e, uint32_t (*rng)(void));
void topo_engine_set_echo_time(topo_engine_t *e, float t);
float topo_engine_echo_secs(const topo_engine_t *e);
/* Interleaved stereo float frames, about -1..1. Advances the clock by frames. */
void topo_engine_render(topo_engine_t *e, float *lr, uint32_t frames);
/* The same, as 24-bit samples in an int32 (the FM-1 codec's format), scaled from the float output. */
void topo_engine_render_i24(topo_engine_t *e, int32_t *lr, uint32_t frames);

#endif
