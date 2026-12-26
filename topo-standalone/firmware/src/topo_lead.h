/* SPDX-License-Identifier: GPL-3.0-only
 * The melody voice: one note at a time, played by hand from the keys. Seven sounds, chosen with SELECT while FX is
 * held. Nothing here generates notes. */
#ifndef TOPO_LEAD_H
#define TOPO_LEAD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { TOPO_LEAD_SINE = 0, TOPO_LEAD_SAW, TOPO_LEAD_SQUARE, TOPO_LEAD_PLUCK,
               TOPO_LEAD_BELL, TOPO_LEAD_FLUTE, TOPO_LEAD_VOICE, TOPO_LEAD_COUNT } topo_lead_shape_t;

/* the lead page: K1-K4 with FX held, each 0..1 */
enum { TOPO_LEAD_CUTOFF, TOPO_LEAD_RESO, TOPO_LEAD_GLIDE, TOPO_LEAD_DECAY, TOPO_LEAD_PARAMS };

typedef struct {
    float sr;
    float param[TOPO_LEAD_PARAMS];
    float cut, cut_t;        /* Hz: the filter's resting cutoff and its target (the knob glides) */
    float damp, damp_t;      /* the filter's damping: lower rings more */
    float att, rel;          /* 0..1: 0.002 to 2 s, and 0.02 to 3 s */
    float att_k, rel_k;
    float glide_k, decay_k;  /* per-sample rates */
    float freq;      /* Hz, sounding now (glides to target) */
    float target;    /* Hz, of the note played */
    float phase;     /* 0..1 */
    float phase2;    /* 0..1: the detuned second sine, or the sub octave under the saw */
    float env;       /* 0..1: loudness */
    float fenv;      /* 0..1: the filter envelope, falling from each new note */
    float ic1, ic2;  /* the filter state */
    float vib;       /* 0..1: how far the vibrato goes, once a note has been held a moment */
    float vib_t, vib_p;   /* seconds since the note began, and the vibrato's phase */
    float slop;      /* 0..1: how far each new note may land from its pitch, to 25 cents */
    float f1[2], f2[2];   /* the voice's two resonances */
    float breath;    /* the flute's air, softened */
    uint32_t rng;
    float bend;      /* 1 = in tune: the loop's voice runs a little off */
    bool attack;     /* the envelope is still rising */
    bool gate;       /* key down */
    uint8_t note;    /* MIDI note sounding (or last sounded) */
    uint8_t shape;   /* topo_lead_shape_t */
} topo_lead_t;

void topo_lead_init(topo_lead_t *l, float sr);
void topo_lead_set_shape(topo_lead_t *l, uint32_t shape);   /* shape is wrapped to 0..TOPO_LEAD_COUNT-1 */
void topo_lead_set_param(topo_lead_t *l, uint32_t which, float v);
void topo_lead_set_env(topo_lead_t *l, float attack, float release);   /* 0..1 each */
const char *topo_lead_shape_name(uint32_t shape);
void topo_lead_note_on(topo_lead_t *l, uint8_t midi);
void topo_lead_note_off(topo_lead_t *l);
float topo_lead_sample(topo_lead_t *l);

#endif
