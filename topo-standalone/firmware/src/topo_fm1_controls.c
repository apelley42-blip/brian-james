/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_fm1_controls.h"
#include "topo_drone.h"
#include "topo_echo.h"
#include "topo_reverb.h"
#include "topo_standalone_core.h"
#include "topo_fm1_keys.h"

volatile int8_t topo_fm1_octave = 0;

#define STEP_KNOB (1.0f / 64.0f)     /* one detent on a drone knob */
#define STEP_ECHO 0.02f              /* one detent on feedback or head */
#define FEEDBACK_MAX 0.9f            /* keeps the echo from running away */
#define STEP_LEVEL 0.05f             /* one detent on a part's level */
#define LEVEL_MAX 1.5f
#define STEP_WET 0.05f               /* one detent on a part's wet send */
#define STEP_DENSITY 5               /* one detent on a part's density, in percent */
#define DENSITY_MAX 200

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void topo_fm1_controls_init(topo_fm1_controls_t *c) {
    c->knob[0] = c->knob[1] = c->knob[2] = c->knob[3] = 0.5f;
    c->feedback = 0.35f;
    c->head = 0.5f;
    c->model = TOPO_REVERB_ROOM;
    c->prev_buttons = 0;
    c->prev_keys = 0;
    c->cursor = 0;
    c->fx_chord = false;
}

/* The held keys as one bit per key (key 0 is F3), so the key edges can be found. */
static uint32_t held_key_bits(const topo_engine_t *e) {
    uint32_t m = 0;
    for (int i = 0; i < (int)e->keys.count; ++i) {
        int k = (int)e->keys.held[i] - (int)TOPO_FM1_FIRST_KEY_MIDI;
        if (k >= 0 && k < (int)TOPO_FM1_KEY_COUNT)
            m |= 1u << k;
    }
    return m;
}

void topo_fm1_controls_update(topo_engine_t *e, topo_fm1_controls_t *c, const int32_t enc[TOPO_FM1_ENC_COUNT],
                              uint32_t buttons) {
    uint32_t rising = buttons & ~c->prev_buttons;
    uint32_t falling = c->prev_buttons & ~buttons;
    c->prev_buttons = buttons;

    bool fx_held = (buttons >> TOPO_FM1_BTN_FX) & 1u;
    if ((rising >> TOPO_FM1_BTN_FX) & 1u)
        c->fx_chord = false;          /* a new hold of FX starts with no chord used */

    uint32_t keys = held_key_bits(e);
    uint32_t key_rising = keys & ~c->prev_keys;
    c->prev_keys = keys;

    if (fx_held) {
        /* FX chord: the garden mix of the cursor part. SELECT moves the cursor and the other encoders edit it. */
        if (enc[TOPO_FM1_ENC_SELECT] != 0) {
            int n = ((int)c->cursor + enc[TOPO_FM1_ENC_SELECT]) % (int)TOPO_FM1_CURSOR_PARTS;
            if (n < 0)
                n += (int)TOPO_FM1_CURSOR_PARTS;
            c->cursor = (uint8_t)n;
            c->fx_chord = true;
        }
        /* the cursor's part id: SHIMMER is 1, so the cursor 0..4 is parts 1..5 */
        uint32_t part = (uint32_t)TOPO_PART_SHIMMER + c->cursor;
        if (enc[TOPO_FM1_ENC_ALGO] != 0) {
            e->voices.level[part] = clampf(e->voices.level[part] + (float)enc[TOPO_FM1_ENC_ALGO] * STEP_LEVEL,
                                           0.0f, LEVEL_MAX);
            c->fx_chord = true;
        }
        if (enc[TOPO_FM1_ENC_PRESET] != 0) {
            e->voices.wet[part] = clampf(e->voices.wet[part] + (float)enc[TOPO_FM1_ENC_PRESET] * STEP_WET, 0.0f, 1.0f);
            c->fx_chord = true;
        }
        if (enc[TOPO_FM1_ENC_K1] != 0) {
            int d = (int)e->sched.part_density[part] + (int)enc[TOPO_FM1_ENC_K1] * STEP_DENSITY;
            e->sched.part_density[part] = (uint8_t)(d < 0 ? 0 : (d > DENSITY_MAX ? DENSITY_MAX : d));
            c->fx_chord = true;
        }
        /* K2 toggles the clock swell and K3 the loop randomness, on any detent (all parts share them) */
        if (enc[TOPO_FM1_ENC_K2] != 0) {
            e->sched.density_swell = !e->sched.density_swell;
            c->fx_chord = true;
        }
        if (enc[TOPO_FM1_ENC_K3] != 0) {
            e->sched.density_random = !e->sched.density_random;
            c->fx_chord = true;
        }
        /* keys 0-4 mute or unmute the part at the same position: 0 SHIMMER, 1 LOW ANCHOR, 2 KALIMBA, 3 GLITCH, 4 STRINGS */
        for (uint32_t k = 0; k < TOPO_FM1_CURSOR_PARTS; ++k) {
            if ((key_rising >> k) & 1u) {
                uint32_t p = (uint32_t)TOPO_PART_SHIMMER + k;
                e->sched.part_on[p] = !e->sched.part_on[p];
                c->fx_chord = true;
            }
        }
    } else {
        /* SELECT: each detent flips the reverb model */
        if (enc[TOPO_FM1_ENC_SELECT] != 0) {
            c->model = c->model == TOPO_REVERB_ROOM ? TOPO_REVERB_SPRING : TOPO_REVERB_ROOM;
            topo_reverb_set_model(&e->rev, (topo_reverb_model_t)c->model);
        }

        /* ALGORITHM: echo feedback */
        if (enc[TOPO_FM1_ENC_ALGO] != 0) {
            c->feedback = clampf(c->feedback + (float)enc[TOPO_FM1_ENC_ALGO] * STEP_ECHO, 0.0f, FEEDBACK_MAX);
            topo_echo_set_feedback(&e->echo, c->feedback);
        }

        /* PRESETS: echo head position */
        if (enc[TOPO_FM1_ENC_PRESET] != 0) {
            c->head = clampf(c->head + (float)enc[TOPO_FM1_ENC_PRESET] * STEP_ECHO, 0.0f, 1.0f);
            topo_echo_set_head2(&e->echo, c->head);
        }
    }

    /* KNOB 1-4: the drone's four knobs, applied together when any of them moved. With FX held, K1-K3 are the garden's. */
    {
        uint32_t moved = 0;
        for (uint32_t i = 0; i < 4; ++i) {
            if (i < 3 && fx_held)     /* with FX held, K1-K3 edit the garden; K4 stays the drone's chorus */
                continue;
            int32_t d = enc[TOPO_FM1_ENC_K1 + i];
            if (d != 0) {
                c->knob[i] = clampf(c->knob[i] + (float)d * STEP_KNOB, 0.0f, 1.0f);
                moved = 1;
            }
        }
        if (moved)
            topo_drone_set_knobs(&e->drone, c->knob[0], c->knob[1], c->knob[2], c->knob[3]);
    }

    /* FX: reverb in or out, on release, unless a FX chord was used during the hold */
    if ((falling >> TOPO_FM1_BTN_FX) & 1u)
        if (!c->fx_chord)
            e->reverb_on = !e->reverb_on;

    /* PLAY: start or stop the garden from the current clock */
    if ((rising >> TOPO_FM1_BTN_PLAY) & 1u) {
        if (e->sched.transport_running)
            topo_scheduler_stop_garden(&e->sched);
        else
            topo_scheduler_start_garden(&e->sched, e->ms);
    }

    /* OCT-/OCT+: one press, one octave, held to -2..+2 */
    if ((rising >> TOPO_FM1_BTN_OCTDN) & 1u)
        if (topo_fm1_octave > -2) topo_fm1_octave--;
    if ((rising >> TOPO_FM1_BTN_OCTUP) & 1u)
        if (topo_fm1_octave < 2) topo_fm1_octave++;
}
