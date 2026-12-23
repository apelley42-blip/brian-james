/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_fm1_controls.h"
#include "topo_drone.h"
#include "topo_echo.h"
#include "topo_reverb.h"
#include "topo_standalone_core.h"

volatile int8_t topo_fm1_octave = 0;

#define STEP_KNOB (1.0f / 64.0f)     /* one detent on a drone knob */
#define STEP_ECHO 0.02f              /* one detent on feedback or head */
#define FEEDBACK_MAX 0.9f            /* keeps the echo from running away */

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void topo_fm1_controls_init(topo_fm1_controls_t *c) {
    c->knob[0] = c->knob[1] = c->knob[2] = c->knob[3] = 0.5f;
    c->feedback = 0.35f;
    c->head = 0.5f;
    c->model = TOPO_REVERB_ROOM;
    c->garden_on = false;
    c->prev_buttons = 0;
}

void topo_fm1_controls_update(topo_engine_t *e, topo_fm1_controls_t *c, const int32_t enc[TOPO_FM1_ENC_COUNT],
                              uint32_t buttons) {
    uint32_t rising = buttons & ~c->prev_buttons;
    c->prev_buttons = buttons;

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

    /* KNOB 1-4: the drone's four knobs, applied together when any of them moved */
    {
        uint32_t moved = 0;
        for (uint32_t i = 0; i < 4; ++i) {
            int32_t d = enc[TOPO_FM1_ENC_K1 + i];
            if (d != 0) {
                c->knob[i] = clampf(c->knob[i] + (float)d * STEP_KNOB, 0.0f, 1.0f);
                moved = 1;
            }
        }
        if (moved)
            topo_drone_set_knobs(&e->drone, c->knob[0], c->knob[1], c->knob[2], c->knob[3]);
    }

    /* FX: reverb in or out (a press, not a hold) */
    if ((rising >> TOPO_FM1_BTN_FX) & 1u)
        e->reverb_on = !e->reverb_on;

    /* PLAY: start or stop the garden from the current clock */
    if ((rising >> TOPO_FM1_BTN_PLAY) & 1u) {
        if (c->garden_on)
            topo_scheduler_stop_garden(&e->sched);
        else
            topo_scheduler_start_garden(&e->sched, e->ms);
        c->garden_on = !c->garden_on;
    }

    /* OCT-/OCT+: one press, one octave, held to -2..+2 */
    if ((rising >> TOPO_FM1_BTN_OCTDN) & 1u)
        if (topo_fm1_octave > -2) topo_fm1_octave--;
    if ((rising >> TOPO_FM1_BTN_OCTUP) & 1u)
        if (topo_fm1_octave < 2) topo_fm1_octave++;
}
