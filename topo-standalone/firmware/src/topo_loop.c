/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_loop.h"
#include "topo_lut.h"
#include "fastmath.h"

void topo_loop_init(topo_loop_t *l, float sr) {
    { uint8_t *z = (uint8_t *)l; for (uint32_t i = 0; i < sizeof *l; i++) z[i] = 0; }
    l->level = 0.8f;
    l->wear = 0.35f;
    l->rng = 0x51AB1E5u;
    topo_lead_init(&l->voice, sr);
}

static void add(topo_loop_t *l, uint32_t t, uint8_t note, bool on) {
    if (l->n < TOPO_LOOP_EVENTS) {
        l->ev[l->n].t = t;
        l->ev[l->n].note = note;
        l->ev[l->n].on = on ? 1u : 0u;
        l->n++;
    }
}

static void start(topo_loop_t *l) {
    l->pos = 0u;
    l->next = 0u;
    l->passes = 0u;
    l->state = TOPO_LOOP_PLAY;
}

static void close_take(topo_loop_t *l) {
    l->len = l->pos < 50u ? 50u : l->pos;
    start(l);
}

/* how worn the copy is by now: part of WEAR at once, the rest over eight times round */
static float worn(const topo_loop_t *l) {
    uint32_t p = l->passes > 8u ? 8u : l->passes;
    return l->wear * (0.4f + 0.075f * (float)p);
}

void topo_loop_tick(topo_loop_t *l, const topo_lead_t *live, uint8_t note, bool gate) {
    if (l->req_rec) {
        l->req_rec = 0u;
        if (l->state == TOPO_LOOP_REC)
            close_take(l);
        else if (l->state == TOPO_LOOP_ARMED)
            l->state = l->len ? TOPO_LOOP_STOPPED : TOPO_LOOP_EMPTY;      /* a second press before any note: never mind */
        else {
            topo_lead_note_off(&l->voice);
            l->state = TOPO_LOOP_ARMED;
            l->last_on = gate ? 1u : 0u;                                  /* a key already down does not start it */
            l->last_note = note;
        }
    }
    if (l->req_play) {
        l->req_play = 0u;
        if (l->state == TOPO_LOOP_REC)
            close_take(l);
        else if (l->state == TOPO_LOOP_PLAY) {
            topo_lead_note_off(&l->voice);
            l->state = TOPO_LOOP_STOPPED;
        } else if (l->len)
            start(l);
    }

    bool change = (gate ? 1u : 0u) != l->last_on || (gate && note != l->last_note);
    if (l->state == TOPO_LOOP_ARMED && change && gate) {
        /* the take starts on its first note, with the lead as it sounds now */
        l->n = 0u;
        l->len = 0u;
        l->pos = 0u;
        l->state = TOPO_LOOP_REC;
        l->voice.shape = live->shape;
        for (uint32_t i = 0; i < TOPO_LEAD_PARAMS; ++i)
            topo_lead_set_param(&l->voice, i, live->param[i]);
        l->voice.vib = live->vib;
        topo_lead_set_env(&l->voice, live->att, live->rel);
        l->voice.cut = l->voice.cut_t;
        l->voice.damp = l->voice.damp_t;
    }
    if (l->state == TOPO_LOOP_REC) {
        if (change)
            add(l, l->pos, note, gate);
        l->pos++;
        if (l->pos >= TOPO_LOOP_MAX_MS || l->n >= TOPO_LOOP_EVENTS)
            close_take(l);
    } else if (l->state == TOPO_LOOP_PLAY) {
        while (l->next < l->n && l->ev[l->next].t <= l->pos) {
            const topo_loop_event_t *e = &l->ev[l->next++];
            if (e->on)
                topo_lead_note_on(&l->voice, e->note);
            else
                topo_lead_note_off(&l->voice);
        }
        if (++l->pos >= l->len) {
            topo_lead_note_off(&l->voice);
            l->pos = 0u;
            l->next = 0u;
            l->passes++;
        }
        /* a worn copy runs unevenly: a slow bend and a wander, up to about 35 cents at full wear */
        l->wob += 0.0007f;
        if (l->wob >= 1.0f) {
            l->wob -= 1.0f;
            l->rng = l->rng * 1664525u + 1013904223u;
            l->drift_t = (float)(int32_t)l->rng * (1.0f / 2147483648.0f);
        }
        l->drift += (l->drift_t - l->drift) * 0.002f;
        l->voice.bend = 1.0f + worn(l) * 0.01f * (topo_fsin(l->wob) + l->drift);
    }
    l->last_on = gate ? 1u : 0u;
    l->last_note = note;
}

float topo_loop_sample(topo_loop_t *l) {
    float x = topo_lead_sample(&l->voice);
    l->lp += (1.0f - 0.85f * worn(l)) * (x - l->lp);
    if (l->lp < 1e-9f && l->lp > -1e-9f)
        l->lp = 0.0f;
    return l->lp * l->level;
}
