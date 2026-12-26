/* SPDX-License-Identifier: GPL-3.0-only
 * The phrase loop: it records the lead notes you play and plays them back round and round on a second lead voice, so
 * you can play over yourself. It keeps notes, not sound: a minute fits in 4 KB. Nothing here makes up notes.
 * REC arms it, the first note starts the take, REC again closes the loop and plays it; PLAY stops and starts it.
 * The buttons only leave a request; the audio side does the work, once a millisecond, so the two never collide. */
#ifndef TOPO_LOOP_H
#define TOPO_LOOP_H

#include <stdbool.h>
#include <stdint.h>
#include "topo_lead.h"

#define TOPO_LOOP_EVENTS 512u
#define TOPO_LOOP_MAX_MS 60000u

typedef enum { TOPO_LOOP_EMPTY, TOPO_LOOP_STOPPED, TOPO_LOOP_ARMED, TOPO_LOOP_REC, TOPO_LOOP_PLAY } topo_loop_state_t;

typedef struct { uint32_t t; uint8_t note, on; } topo_loop_event_t;

typedef struct {
    topo_loop_event_t ev[TOPO_LOOP_EVENTS];
    uint32_t n, next;        /* events kept, and the next to play */
    uint32_t len, pos;       /* ms */
    uint32_t passes;         /* times round: the copy wears as it goes */
    volatile uint8_t state;  /* topo_loop_state_t */
    volatile uint8_t req_rec, req_play;
    uint8_t last_note, last_on;
    float level, wear;       /* 0..1 */
    float lp;                /* the worn copy's dulled highs */
    float wob, drift, drift_t;
    uint32_t rng;
    topo_lead_t voice;
} topo_loop_t;

void topo_loop_init(topo_loop_t *l, float sr);
/* once a millisecond, with the live lead's note and gate */
void topo_loop_tick(topo_loop_t *l, const topo_lead_t *live, uint8_t note, bool gate);
float topo_loop_sample(topo_loop_t *l);

#endif
