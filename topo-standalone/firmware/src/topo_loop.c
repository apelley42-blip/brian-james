/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_loop.h"
#include "topo_lut.h"
#include "fastmath.h"

#define STOP_RATE (1.0f / 1100.0f)   /* PLAY: about a second from full speed to a stop */
#define GLIDE_RATE (1.0f / 350.0f)   /* half speed and reverse */

void topo_loop_init(topo_loop_t *l, float sr) {
    { uint8_t *z = (uint8_t *)l; for (uint32_t i = 0; i < sizeof *l; i++) z[i] = 0; }
    l->level = 0.8f;
    l->wear = 0.35f;
    l->rng = 0x51AB1E5u;
    for (uint32_t i = 0; i < TOPO_LOOPS; ++i)
        topo_lead_init(&l->layer[i].voice, sr);
}

topo_loop_state_t topo_loop_state(const topo_loop_t *l) {
    if (l->take)
        return (topo_loop_state_t)l->take;
    return !l->used ? TOPO_LOOP_EMPTY : l->run == 1u ? TOPO_LOOP_PLAY : TOPO_LOOP_STOPPED;
}

bool topo_loop_silent(const topo_loop_t *l) {
    for (uint32_t i = 0; i < TOPO_LOOPS; ++i)
        if (l->layer[i].voice.env > 0.0f)
            return false;
    return !l->take && !l->run;
}

static float target(const topo_loop_t *l) {
    return l->run != 1u ? 0.0f : (l->reverse ? -1.0f : 1.0f) * (l->half ? 0.5f : 1.0f);
}

static void rewind_layer(const topo_loop_t *l, topo_loop_layer_t *y) {
    y->pos = l->reverse ? (float)y->len : 0.0f;
    y->passes = 0u;
    y->at = 0u;
    y->fresh = true;
}

static void start(topo_loop_t *l) {
    l->run = 1u;
    l->rate = target(l);
    for (uint32_t i = 0; i < l->used; ++i)
        rewind_layer(l, &l->layer[i]);
}

static void close_take(topo_loop_t *l) {
    topo_loop_layer_t *y = &l->layer[l->used];
    y->len = l->take_ms < 50u ? 50u : l->take_ms;
    l->take = 0u;
    l->used++;
    if (l->run == 1u)
        rewind_layer(l, y);          /* the others carry on where they are */
    else
        start(l);
}

static void begin_take(topo_loop_t *l, const topo_lead_t *live) {
    topo_loop_layer_t *y = &l->layer[l->used];
    topo_lead_t *v = &y->voice;
    y->n = 0u;
    l->take_ms = 0u;
    l->take = TOPO_LOOP_REC;
    /* the lead as it sounds now goes with the loop */
    v->shape = live->shape;
    for (uint32_t i = 0; i < TOPO_LEAD_PARAMS; ++i)
        topo_lead_set_param(v, i, live->param[i]);
    v->vib = live->vib;
    v->slop = live->slop;
    topo_lead_set_env(v, live->att, live->rel);
    v->cut = v->cut_t;
    v->damp = v->damp_t;
}

/* how worn a copy is by now: part of WEAR at once, the rest over eight times round */
static float worn(const topo_loop_t *l, const topo_loop_layer_t *y) {
    uint32_t p = y->passes > 8u ? 8u : y->passes;
    return l->wear * (0.4f + 0.075f * (float)p);
}

/* one loop, one millisecond on (or back): sound what the notes say at the new place */
static void move(const topo_loop_t *l, topo_loop_layer_t *y) {
    bool jump = y->fresh;
    if (!jump) {
        y->pos += l->rate;
        if (y->pos >= (float)y->len || y->pos < 0.0f) {
            y->pos += y->pos < 0.0f ? (float)y->len : -(float)y->len;
            y->passes++;
            jump = true;
        }
    }
    uint32_t at = jump ? 0u : y->at;
    while (at < y->n && (float)y->ev[at].t <= y->pos)
        at++;
    while (at > 0u && (float)y->ev[at - 1u].t > y->pos)
        at--;
    if (jump)
        topo_lead_note_off(&y->voice);
    if (jump || at != y->at) {
        if (at > 0u && y->ev[at - 1u].on)
            topo_lead_note_on(&y->voice, y->ev[at - 1u].note);
        else
            topo_lead_note_off(&y->voice);
    }
    y->at = at;
    y->fresh = false;
}

void topo_loop_tick(topo_loop_t *l, const topo_lead_t *live, uint8_t note, bool gate) {
    if (l->req_rec) {
        l->req_rec = 0u;
        if (l->take == TOPO_LOOP_REC)
            close_take(l);
        else if (l->take == TOPO_LOOP_ARMED)
            l->take = 0u;                                  /* a second press before any note: never mind */
        else if (l->used < TOPO_LOOPS) {
            l->take = TOPO_LOOP_ARMED;
            l->last_on = gate ? 1u : 0u;                   /* a key already down does not start it */
            l->last_note = note;
        } else
            l->full = 1u;
    }
    if (l->req_undo) {                                     /* the take, or else the newest loop, goes */
        l->req_undo = 0u;
        if (l->take)
            l->take = 0u;
        else if (l->used) {
            l->used--;
            topo_lead_note_off(&l->layer[l->used].voice);
            if (!l->used)
                l->run = 0u;
        }
    }
    if (l->req_play) {
        l->req_play = 0u;
        if (l->take == TOPO_LOOP_REC)
            close_take(l);
        else if (l->run == 1u)
            l->run = 2u;
        else if (l->used)
            start(l);
    }

    bool change = (gate ? 1u : 0u) != l->last_on || (gate && note != l->last_note);
    if (l->take == TOPO_LOOP_ARMED && change && gate)
        begin_take(l, live);
    if (l->take == TOPO_LOOP_REC) {
        topo_loop_layer_t *y = &l->layer[l->used];
        if (change && y->n < TOPO_LOOP_EVENTS) {
            topo_loop_event_t *e = &y->ev[y->n++];
            e->t = l->take_ms;
            e->note = note;
            e->on = gate ? 1u : 0u;
        }
        l->take_ms++;
        if (l->take_ms >= TOPO_LOOP_MAX_MS || y->n >= TOPO_LOOP_EVENTS)
            close_take(l);
    }
    l->last_on = gate ? 1u : 0u;
    l->last_note = note;

    if (!l->run)
        return;
    float to = target(l), step = l->run == 2u ? STOP_RATE : GLIDE_RATE;
    l->rate = l->rate < to ? fm_minf(l->rate + step, to) : fm_maxf(l->rate - step, to);
    if (l->run == 2u && l->rate > -0.03f && l->rate < 0.03f) {
        l->run = 0u;
        for (uint32_t i = 0; i < l->used; ++i)
            topo_lead_note_off(&l->layer[i].voice);
        return;
    }
    /* a worn copy runs unevenly: a slow bend and a wander, up to about 35 cents at full wear */
    l->wob += 0.0007f;
    if (l->wob >= 1.0f) {
        l->wob -= 1.0f;
        l->rng = l->rng * 1664525u + 1013904223u;
        l->drift_t = (float)(int32_t)l->rng * (1.0f / 2147483648.0f);
    }
    l->drift += (l->drift_t - l->drift) * 0.002f;
    float uneven = 0.01f * (topo_fsin(l->wob) + l->drift);
    for (uint32_t i = 0; i < l->used; ++i) {
        topo_loop_layer_t *y = &l->layer[i];
        move(l, y);
        y->voice.bend = fm_fabsf(l->rate) * (1.0f + worn(l, y) * uneven);
    }
}

float topo_loop_sample(topo_loop_t *l) {
    float sum = 0.0f;
    for (uint32_t i = 0; i < TOPO_LOOPS; ++i) {
        topo_loop_layer_t *y = &l->layer[i];
        if (y->voice.env <= 0.0f && !y->voice.gate && y->lp == 0.0f)
            continue;
        y->lp += (1.0f - 0.85f * worn(l, y)) * (topo_lead_sample(&y->voice) - y->lp);
        if (y->lp < 1e-9f && y->lp > -1e-9f)
            y->lp = 0.0f;
        sum += y->lp;
    }
    return sum * l->level;
}
