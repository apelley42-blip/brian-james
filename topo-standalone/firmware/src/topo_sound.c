/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_sound.h"

#define SHAPE(n, a, b, c, d) ((uint32_t)(n) << 24 | (uint32_t)(d) << 18 | (c) << 12 | (b) << 6 | (a))

/* pad, lead, reverb, on, {detune, warble, filter, chorus}, {cutoff, reso, glide, decay}, echo, tape, dust,
 * sweep speed, sweep depth, echo time, balance, loop level, loop wear,
 * pad attack and release, lead attack and release, vibrato,
 * crush, sub, tuning, frozen level, one-finger chords, their shape */
const topo_sound_t TOPO_SOUND_START = {TOPO_DRONE_PD_HYBRID, TOPO_LEAD_SINE, TOPO_REVERB_ROOM, 1,
    {0.25f, 0.72f, 0.38f, 0.60f}, {0.45f, 0.60f, 0.25f, 0.45f}, 0.45f, 0.35f, 0.0f, 0.25f, 0.30f, 0.33f, 0.50f, 0.80f, 0.35f,
     0.55f, 0.61f, 0.20f, 0.57f, 0.35f,
     0.00f, 0.00f, 0.00f, 0.70f, 0, SHAPE(3, 3, 7, 10, 14)};

const topo_sound_t TOPO_SOUND_FACTORY[TOPO_SOUND_SLOTS] = {
    /* a washed-out polysynth pad with the filtered saw */
    {TOPO_DRONE_OB_PAD, TOPO_LEAD_SAW, TOPO_REVERB_PLATE, 1,
     {0.60f, 0.55f, 0.45f, 0.70f}, {0.42f, 0.70f, 0.30f, 0.50f}, 0.40f, 0.60f, 0.25f, 0.20f, 0.45f, 0.40f, 0.50f, 0.80f, 0.40f,
     0.62f, 0.72f, 0.20f, 0.57f, 0.40f,
     0.00f, 0.25f, 0.25f, 0.70f, 0, SHAPE(3, 3, 7, 10, 14)},
    /* an old school film: organ, soft square, worn tape */
    {TOPO_DRONE_TAPE_ORGAN, TOPO_LEAD_SQUARE, TOPO_REVERB_SPRING, 1,
     {0.35f, 0.90f, 0.55f, 0.40f}, {0.30f, 0.35f, 0.20f, 0.35f}, 0.35f, 0.80f, 0.45f, 0.35f, 0.20f, 0.30f, 0.50f, 0.80f, 0.60f,
     0.50f, 0.60f, 0.15f, 0.50f, 0.45f,
     0.35f, 0.20f, 0.40f, 0.70f, 0, SHAPE(3, 4, 7, 11, 14)},
    /* strings and plucks into a long echo */
    {TOPO_DRONE_SOLINA_STRING, TOPO_LEAD_PLUCK, TOPO_REVERB_PLATE, 1,
     {0.50f, 0.45f, 0.60f, 0.80f}, {0.65f, 0.25f, 0.00f, 0.55f}, 0.60f, 0.40f, 0.10f, 0.15f, 0.50f, 0.68f, 0.55f, 0.80f, 0.35f,
     0.65f, 0.74f, 0.05f, 0.60f, 0.15f,
     0.00f, 0.15f, 0.15f, 0.70f, 0, SHAPE(4, 3, 7, 10, 14)},
    /* dark and slow: a choir, a sine, almost no highs */
    {TOPO_DRONE_VOX_CHOIR, TOPO_LEAD_SINE, TOPO_REVERB_PLATE, 1,
     {0.70f, 0.80f, 0.30f, 0.60f}, {0.50f, 0.30f, 0.45f, 0.60f}, 0.55f, 0.70f, 0.35f, 0.08f, 0.60f, 0.55f, 0.50f, 0.80f, 0.50f,
     0.75f, 0.80f, 0.40f, 0.65f, 0.55f,
     0.10f, 0.35f, 0.30f, 0.70f, 0, SHAPE(3, 5, 7, 12, 14)},
};

void topo_sound_get(topo_sound_t *s, const topo_engine_t *e, const topo_fm1_controls_t *c) {
    s->pad = (uint32_t)e->drone.engine;
    s->lead = e->lead.shape;
    s->model = c->model;
    s->reverb_on = e->reverb_on ? 1u : 0u;
    for (uint32_t i = 0; i < 4u; ++i) {
        s->knob[i] = c->knob[i];
        s->lead_param[i] = e->lead.param[i];
    }
    s->feedback = c->feedback;
    s->tape = e->tape.amount_t;
    s->dust = e->tape.dust_t;
    s->sweep_rate = e->sweep_rate;
    s->sweep_depth = e->sweep_depth;
    s->echo_time = e->echo_time;
    s->balance = e->balance;
    s->loop_level = e->loop.level;
    s->loop_wear = e->loop.wear;
    s->vibrato = e->lead.vib;
    s->pad_att = e->drone.att;
    s->pad_rel = e->drone.rel;
    s->lead_att = e->lead.att;
    s->lead_rel = e->lead.rel;
    s->crush = e->crush;
    s->sub = e->sub;
    s->tuning = e->lead.slop;
    s->freeze_level = e->freeze_level;
    s->one_finger = e->keys.one_finger ? 1u : 0u;
    s->shape = SHAPE(e->keys.shape_n, e->keys.shape[0], e->keys.shape[1], e->keys.shape[2], e->keys.shape[3]);
}

/* 0..max; anything that is not a number becomes 0 */
static float in(float v, float max) { return v > 0.0f ? (v > max ? max : v) : 0.0f; }

void topo_sound_set(const topo_sound_t *s, topo_engine_t *e, topo_fm1_controls_t *c) {
    topo_drone_set_engine(&e->drone, (topo_drone_engine_t)(s->pad % TOPO_DRONE_COUNT));
    topo_lead_set_shape(&e->lead, s->lead);
    c->model = s->model % TOPO_REVERB_COUNT;
    topo_reverb_set_model(&e->rev, (topo_reverb_model_t)c->model);
    e->reverb_on = s->reverb_on != 0u;
    for (uint32_t i = 0; i < 4u; ++i) {
        c->knob[i] = in(s->knob[i], 1.0f);
        topo_lead_set_param(&e->lead, i, in(s->lead_param[i], 1.0f));
    }
    topo_drone_set_knobs(&e->drone, c->knob[0], c->knob[1], c->knob[2], c->knob[3]);
    c->feedback = in(s->feedback, 0.9f);
    topo_echo_set_feedback(&e->echo, c->feedback);
    topo_tape_set_amount(&e->tape, in(s->tape, 1.0f));
    topo_tape_set_dust(&e->tape, in(s->dust, 1.0f));
    e->sweep_rate = in(s->sweep_rate, 1.0f);
    e->sweep_depth = in(s->sweep_depth, 1.0f);
    topo_engine_set_echo_time(e, in(s->echo_time, 1.0f));
    e->balance = in(s->balance, 1.0f);
    e->loop.level = in(s->loop_level, 1.0f);
    e->loop.wear = in(s->loop_wear, 1.0f);
    e->lead.vib = in(s->vibrato, 1.0f);
    topo_drone_set_env(&e->drone, in(s->pad_att, 1.0f), in(s->pad_rel, 1.0f));
    topo_lead_set_env(&e->lead, in(s->lead_att, 1.0f), in(s->lead_rel, 1.0f));
    e->crush = in(s->crush, 1.0f);
    e->sub = in(s->sub, 1.0f);
    e->lead.slop = in(s->tuning, 1.0f);
    e->freeze_level = in(s->freeze_level, 1.0f);
    e->keys.one_finger = s->one_finger == 1u;
    {
        uint32_t n = s->shape >> 24;
        for (uint32_t i = 0; i < 4u; ++i)
            e->keys.shape[i] = (uint8_t)(s->shape >> (6u * i) & 63u);
        e->keys.shape_n = (uint8_t)(n >= 1u && n <= 4u ? n : 3u);
    }
}
