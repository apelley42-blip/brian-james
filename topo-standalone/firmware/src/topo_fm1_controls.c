/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_fm1_controls.h"
#include "topo_drone.h"
#include "topo_echo.h"
#include "topo_reverb.h"
#include "topo_lead.h"
#include "topo_fm1_keys.h"

volatile int8_t topo_fm1_octave = 0;

#define STEP_KNOB (1.0f / 64.0f)     /* one detent on a drone knob */
#define STEP_ECHO 0.02f              /* one detent on feedback */
#define STEP_FX 0.02f                /* one detent on tape or dust */
#define FEEDBACK_MAX 0.9f            /* keeps the echo from running away */

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void topo_fm1_controls_init(topo_fm1_controls_t *c) {
    /* the values topo_engine_init gives the drone and the echo, so the screen is right and the first turn does not jump */
    c->knob[0] = 0.25f; c->knob[1] = 0.72f; c->knob[2] = 0.38f; c->knob[3] = 0.60f;
    c->feedback = 0.45f;
    c->model = TOPO_REVERB_ROOM;
    c->prev_buttons = 0;
    c->fx_chord = false;
    c->fx_ms = 0;
    c->load = c->save = -1;
}

void topo_fm1_controls_update(topo_engine_t *e, topo_fm1_controls_t *c, const int32_t enc[TOPO_FM1_ENC_COUNT],
                              uint32_t buttons) {
    uint32_t rising = buttons & ~c->prev_buttons;
    uint32_t falling = c->prev_buttons & ~buttons;
    c->prev_buttons = buttons;
    bool fx_held = (buttons >> TOPO_FM1_BTN_FX) & 1u;
    if ((rising >> TOPO_FM1_BTN_FX) & 1u)
    {
        c->fx_chord = false;          /* a new FX hold starts with no chord used */
        c->fx_ms = e->ms;
    }

    if (fx_held) {
        /* the FX page: the lead, the tape and the dust. Any turn makes this hold a chord. */
        for (uint32_t i = 0; i < TOPO_FM1_ENC_COUNT; ++i)
            if (enc[i] != 0)
                c->fx_chord = true;
        if (enc[TOPO_FM1_ENC_SELECT] != 0) {
            int n = ((int)e->lead.shape + (int)enc[TOPO_FM1_ENC_SELECT]) % (int)TOPO_LEAD_COUNT;
            topo_lead_set_shape(&e->lead, (uint32_t)(n < 0 ? n + (int)TOPO_LEAD_COUNT : n));
        }
        if (enc[TOPO_FM1_ENC_ALGO] != 0)
            topo_tape_set_amount(&e->tape, e->tape.amount_t + (float)enc[TOPO_FM1_ENC_ALGO] * STEP_FX);
        if (enc[TOPO_FM1_ENC_PRESET] != 0)
            topo_tape_set_dust(&e->tape, e->tape.dust_t + (float)enc[TOPO_FM1_ENC_PRESET] * STEP_FX);
        for (uint32_t i = 0; i < TOPO_LEAD_PARAMS; ++i)
            if (enc[TOPO_FM1_ENC_K1 + i] != 0)
                topo_lead_set_param(&e->lead, i, e->lead.param[i] + (float)enc[TOPO_FM1_ENC_K1 + i] * STEP_KNOB);
    } else if ((buttons >> TOPO_FM1_BTN_LFO) & 1u) {
        /* the LFO page: the pad's sweep, the echo's time, the balance and the loop */
        float k[4] = {e->sweep_rate, e->sweep_depth, e->echo_time, e->balance};
        for (uint32_t i = 0; i < 4; ++i)
            k[i] = clampf(k[i] + (float)enc[TOPO_FM1_ENC_K1 + i] * STEP_KNOB, 0.0f, 1.0f);
        e->sweep_rate = k[0];
        e->sweep_depth = k[1];
        if (enc[TOPO_FM1_ENC_K3] != 0)
            topo_engine_set_echo_time(e, k[2]);
        e->balance = k[3];
        e->lead.vib = clampf(e->lead.vib + (float)enc[TOPO_FM1_ENC_SELECT] * STEP_FX, 0.0f, 1.0f);
        e->loop.level = clampf(e->loop.level + (float)enc[TOPO_FM1_ENC_ALGO] * STEP_FX, 0.0f, 1.0f);
        e->loop.wear = clampf(e->loop.wear + (float)enc[TOPO_FM1_ENC_PRESET] * STEP_FX, 0.0f, 1.0f);
    } else if ((buttons >> TOPO_FM1_BTN_SEQ) & 1u) {
        /* the SEQ page: how the pad and the lead come and go */
        const int32_t *k = &enc[TOPO_FM1_ENC_K1];
        if (k[0] != 0 || k[1] != 0)
            topo_drone_set_env(&e->drone, e->drone.att + (float)k[0] * STEP_KNOB, e->drone.rel + (float)k[1] * STEP_KNOB);
        if (k[2] != 0 || k[3] != 0)
            topo_lead_set_env(&e->lead, e->lead.att + (float)k[2] * STEP_KNOB, e->lead.rel + (float)k[3] * STEP_KNOB);
    } else {
        /* SELECT: each detent steps the reverb model */
        if (enc[TOPO_FM1_ENC_SELECT] != 0) {
            int m = ((int)c->model + (int)enc[TOPO_FM1_ENC_SELECT]) % (int)TOPO_REVERB_COUNT;
            c->model = (uint32_t)(m < 0 ? m + (int)TOPO_REVERB_COUNT : m);
            topo_reverb_set_model(&e->rev, (topo_reverb_model_t)c->model);
        }
        /* ALGORITHM: echo feedback */
        if (enc[TOPO_FM1_ENC_ALGO] != 0) {
            c->feedback = clampf(c->feedback + (float)enc[TOPO_FM1_ENC_ALGO] * STEP_ECHO, 0.0f, FEEDBACK_MAX);
            topo_echo_set_feedback(&e->echo, c->feedback);
        }
        /* PRESETS: the drone's engine (11 modes), one detent per engine */
        if (enc[TOPO_FM1_ENC_PRESET] != 0) {
            int n = (int)e->drone.engine + (int)enc[TOPO_FM1_ENC_PRESET];
            if (n < 0) n = 0;
            if (n > (int)TOPO_DRONE_COUNT - 1) n = (int)TOPO_DRONE_COUNT - 1;
            topo_drone_set_engine(&e->drone, (topo_drone_engine_t)n);
        }
        /* KNOB 1-4: the drone's four knobs, applied together when any of them moved */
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

    /* FX: reverb in or out, on release */
    if ((falling >> TOPO_FM1_BTN_FX) & 1u)
        if (!c->fx_chord && e->ms - c->fx_ms < 400u)
            e->reverb_on = !e->reverb_on;

    /* REC and PLAY: the loop */
    if ((rising >> TOPO_FM1_BTN_REC) & 1u)
        e->loop.req_rec = 1u;
    if ((rising >> TOPO_FM1_BTN_PLAY) & 1u)
        e->loop.req_play = 1u;

    /* the sounds: a tap loads, SAVE held keeps */
    {
        static const uint8_t SLOT[4] = {TOPO_FM1_BTN_SEL, TOPO_FM1_BTN_ENV, TOPO_FM1_BTN_EDIT, TOPO_FM1_BTN_GLO};
        bool save_held = (buttons >> TOPO_FM1_BTN_SAVE) & 1u;
        for (int i = 0; i < 4; ++i)
            if ((rising >> SLOT[i]) & 1u) {
                if (save_held) c->save = (int8_t)i;
                else c->load = (int8_t)i;
            }
        if (((rising >> TOPO_FM1_BTN_HOME) & 1u) && !save_held)
            c->load = 4;
    }

    /* OCT-/OCT+: one press, one octave, held to -2..+2 */
    if ((rising >> TOPO_FM1_BTN_OCTDN) & 1u)
        if (topo_fm1_octave > -2) topo_fm1_octave--;
    if ((rising >> TOPO_FM1_BTN_OCTUP) & 1u)
        if (topo_fm1_octave < 2) topo_fm1_octave++;
}
