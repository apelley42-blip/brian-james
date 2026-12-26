/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_engine.h"
#include "topo_lut.h"
#include "fastmath.h"

#define ENGINE_SR_INT 44100u

/* the pad engines differ by over 10 dB as Topo has them: each one's gain to about the same loudness (measured on a
 * four-note chord), so changing engine does not upset the balance */
static const float PAD_TRIM[TOPO_DRONE_COUNT] = {0.81f, 1.27f, 1.16f, 1.00f, 2.75f, 2.40f, 1.90f, 1.82f, 1.82f, 1.17f, 0.98f};

/* as it is up to 0.7, then rounded off towards 1: a full mix leans on it instead of clipping */
static float round_off(float x) {
    float a = fm_fabsf(x);
    if (a <= 0.7f)
        return x;
    float u = (a - 0.7f) * (1.0f / 0.3f), y = 0.7f + 0.3f * u / (1.0f + u);
    return x < 0.0f ? -y : y;
}

void topo_engine_init(topo_engine_t *e, uint32_t (*rng)(void)) {
    topo_reverb_init(&e->rev, TOPO_REVERB_ROOM);
    e->reverb_on = true;
    topo_echo_init(&e->echo);
    topo_engine_set_echo_time(e, 0.33f);
    topo_echo_set_feedback(&e->echo, 0.45f);
    topo_echo_set_head2(&e->echo, 0.75f);
    topo_drone_init(&e->drone, TOPO_ENGINE_SR, 72.0f);
    topo_drone_set_engine(&e->drone, TOPO_DRONE_PD_HYBRID);
    topo_drone_set_knobs(&e->drone, 0.25f, 0.72f, 0.38f, 0.60f);
    topo_keys_init(&e->keys);
    topo_lead_init(&e->lead, TOPO_ENGINE_SR);
    topo_loop_init(&e->loop, TOPO_ENGINE_SR);
    e->sweep_rate = 0.25f;
    e->sweep_depth = 0.30f;
    e->sweep_phase = 0.0f;
    e->balance = 0.5f;
    e->crush = e->crush_p = e->crush_pad = e->crush_lead = 0.0f;
    e->sub = e->sub_e = e->sub_p = 0.0f;
    e->sub_f = e->sub_t = 60.0f;
    e->sub_on = false;
    e->freeze_level = 0.7f;
    e->pad_g = PAD_TRIM[TOPO_DRONE_PD_HYBRID];
    e->lead_g = 0.6f;
    topo_tape_init(&e->tape, TOPO_ENGINE_SR);
    topo_tape_set_amount(&e->tape, 0.35f);
    e->rng = rng;
    e->ms = 0u;
    e->next_tick_sample = 0u;
    e->sample_index = 0u;
}

float topo_engine_echo_secs(const topo_engine_t *e) {
    return 0.1f * fm_exp2f(5.8f * e->echo_time);
}

void topo_engine_set_echo_time(topo_engine_t *e, float t) {
    e->echo_time = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    topo_echo_set_length_secs(&e->echo, topo_engine_echo_secs(e));
}

/* one millisecond of control: the keys into the pad and the lead, the loop, and the pad's filter sweep */
static void control_tick(topo_engine_t *e) {
    topo_keys_sync_drone(&e->keys, &e->drone);
    /* the melody: its own key state (topo_fm1_keys.c), so it is not limited by the chord's five notes */
    if (e->keys.lead_gate) {
        if (!e->lead.gate || e->lead.note != e->keys.lead_note)
            topo_lead_note_on(&e->lead, e->keys.lead_note);
    } else {
        topo_lead_note_off(&e->lead);
    }
    topo_loop_tick(&e->loop, &e->lead, e->keys.lead_note, e->keys.lead_gate);
    /* the sub: the chord's lowest note, brought down by octaves to between 45 and 90 Hz */
    e->sub_on = e->keys.count != 0u;
    if (e->sub_on) {
        uint8_t low = e->keys.held[0];
        for (uint8_t i = 1; i < e->keys.count; ++i)
            if (e->keys.held[i] < low) low = e->keys.held[i];
        e->sub_t = 440.0f * fm_exp2f(((float)low - 69.0f) / 12.0f);
        while (e->sub_t > 90.0f) e->sub_t *= 0.5f;
    }
    /* the sweep: from 50 s round to 1 s, up to two octaves each way */
    e->sweep_phase += 0.001f * 0.02f * fm_exp2f(5.64f * e->sweep_rate);
    if (e->sweep_phase >= 1.0f) e->sweep_phase -= 1.0f;
    e->drone.cut_mul = fm_exp2f(2.0f * e->sweep_depth * topo_fsin(e->sweep_phase));
}

/* an old sampler: fewer samples a second (down to 4,800) and fewer steps (down to 6 bits), both on one amount */
static void crush(topo_engine_t *e, float *pad, float *lead) {
    e->crush_p += fm_exp2f(-3.2f * e->crush);
    if (e->crush_p >= 1.0f) {
        float steps = fm_exp2f(14.0f - 9.0f * e->crush), inv = 1.0f / steps;
        e->crush_p -= 1.0f;
        e->crush_pad = fm_floorf(*pad * steps + 0.5f) * inv;
        e->crush_lead = fm_floorf(*lead * steps + 0.5f) * inv;
    }
    *pad = e->crush_pad;
    *lead = e->crush_lead;
}

static float sub_sample(topo_engine_t *e) {
    e->sub_e += e->sub_on ? (1.0f - e->sub_e) * 0.00015f : -e->sub_e * 0.00006f;
    if (!e->sub_on && e->sub_e < 1e-4f)
        e->sub_e = 0.0f;
    if (e->sub <= 0.0f || e->sub_e <= 0.0f)
        return 0.0f;
    e->sub_f += (e->sub_t - e->sub_f) * 0.0006f;
    e->sub_p += e->sub_f * (1.0f / TOPO_ENGINE_SR);
    if (e->sub_p >= 1.0f) e->sub_p -= 1.0f;
    float p2 = e->sub_p * 2.0f;
    if (p2 >= 1.0f) p2 -= 1.0f;
    /* a little of the octave above, so small speakers have something to show for it */
    return 0.45f * e->sub * e->sub_e * (topo_fsin(e->sub_p) + 0.2f * topo_fsin(p2));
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
        const float b = e->balance;
        e->pad_g += ((b <= 0.5f ? 1.0f : 2.0f - 2.0f * b) * PAD_TRIM[e->drone.engine] - e->pad_g) * 0.001f;
        e->lead_g += (1.2f * b - e->lead_g) * 0.001f;
        float lead = e->lead_g * (topo_lead_sample(&e->lead) + topo_loop_sample(&e->loop));
        if (e->pad_g < 1e-6f)
            e->pad_g = 0.0f;
        float pad = e->pad_g * 0.25f * (dl + dr);
        if (e->crush > 0.0f)
            crush(e, &pad, &lead);
        float dry = pad + lead;
        /* the 1e-15 is far below hearing: it keeps the dying tails off vanishingly small numbers, which are slow */
        float send = pad + 0.6f * lead + 1e-15f;
        float rl, rr;
        topo_reverb_tick(&e->rev, send, &rl, &rr);
        if (!e->reverb_on)
            rl = rr = 0.0f;
        float wl, wr;
        topo_reverb_freeze_tick(&e->rev, send, &wl, &wr);
        const float low = sub_sample(e), wash = 3.0f * e->freeze_level;    /* 3: the held wash beside the pad it came from */
        float el, er, xl, xr;
        const float hg[4] = {1.0f, 1.0f, 0.5f, 0.5f};
        topo_echo_tick(&e->echo, send * 0.5f, hg, 0.25f, 0.001f, &el, &er, &xl, &xr);
        float ol = dry * 0.7f + (rl + wash * wl) * 0.5f + el * 0.3f + xl * 0.2f + low;
        float or_ = dry * 0.7f + (rr + wash * wr) * 0.5f + er * 0.3f + xr * 0.2f + low;
        topo_tape_process(&e->tape, &ol, &or_);
        lr[2 * f] = round_off(ol);
        lr[2 * f + 1] = round_off(or_);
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
