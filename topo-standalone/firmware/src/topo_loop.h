/* SPDX-License-Identifier: GPL-3.0-only
 * The phrase loops: up to three takes of the lead's notes, each going round at its own length on its own lead voice, so
 * they drift against each other while you play over them. They keep notes, not sound. Nothing here makes up notes.
 * REC arms a new loop, the first note starts the take, REC again closes it; PLAY stops them all, slowing down like a
 * tape, and starts them again. Half speed is an octave down; reverse plays the notes from the end to the start.
 * The buttons only leave a request; the audio side does the work, once a millisecond, so the two never collide. */
#ifndef TOPO_LOOP_H
#define TOPO_LOOP_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_lead.h"

#define TOPO_LOOPS 3u
#define TOPO_LOOP_EVENTS 512u
#define TOPO_LOOP_MAX_MS 60000u

typedef enum { TOPO_LOOP_EMPTY, TOPO_LOOP_STOPPED, TOPO_LOOP_ARMED, TOPO_LOOP_REC, TOPO_LOOP_PLAY } topo_loop_state_t;

typedef struct { uint32_t t; uint8_t note, on; } topo_loop_event_t;

typedef struct {
    topo_loop_event_t ev[TOPO_LOOP_EVENTS];
    uint32_t n, at;          /* events kept, and how many of them lie at or before pos */
    uint32_t len;            /* ms */
    float pos;
    uint32_t passes;         /* times round: the copy wears as it goes */
    bool fresh;              /* pos has jumped: sound whatever is there */
    float lp;                /* the worn copy's dulled highs */
    topo_lead_t voice;
} topo_loop_layer_t;

typedef struct {
    topo_loop_layer_t layer[TOPO_LOOPS];
    volatile uint8_t used;                  /* loops kept */
    volatile uint8_t take;                  /* 0, or TOPO_LOOP_ARMED or TOPO_LOOP_REC: the loop after the last */
    volatile uint8_t run;                   /* 0 stopped, 1 playing, 2 slowing to a stop */
    volatile uint8_t req_rec, req_play, req_undo;
    volatile uint8_t full;                  /* REC was pressed with no room: the app says so and clears it */
    volatile bool half, reverse;
    volatile uint32_t take_ms;
    uint8_t last_note, last_on;
    float rate;                             /* -1 .. 1: the tape's speed, gliding */
    float level, wear;                      /* 0..1 */
    float wob, drift, drift_t;
    uint32_t rng;
} topo_loop_t;

void topo_loop_init(topo_loop_t *l, float sr);
/* once a millisecond, with the live lead's note and gate */
void topo_loop_tick(topo_loop_t *l, const topo_lead_t *live, uint8_t note, bool gate);
float topo_loop_sample(topo_loop_t *l);
topo_loop_state_t topo_loop_state(const topo_loop_t *l);
bool topo_loop_silent(const topo_loop_t *l);     /* nothing sounding, playing or being recorded */

#endif
