/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1 audio glue for the standalone: a half-buffer DMA ISR (ALNK0 -> codec) that renders the engine into the
 * free half. Uses the same codec calls as Topo (bsp/boards/fm1/fm1_audio.h). */
#ifndef TOPO_FM1_AUDIO_H
#define TOPO_FM1_AUDIO_H

#include "topo_engine.h"

#define TOPO_AUDIO_HALF_FRAMES 128u   /* 2.9 ms at 44.1 kHz, as Topo's half buffer */
#define TOPO_AUDIO_BUDGET_US 2900u    /* a half must render in less than this */

/* Render timing per half-buffer, for the device check: last and worst time in microseconds, and how many halves
 * went over TOPO_AUDIO_BUDGET_US. */
typedef struct {
    uint32_t halves, last_us, max_us, overruns;
} topo_audio_stats_t;
extern topo_audio_stats_t topo_audio_stats;

/* Points the ISR at the engine and starts the codec. Call once after topo_engine_init. */
void topo_audio_start(topo_engine_t *e);
/* The main loop's key scan: notes is fm1_in.notes, buttons is fm1_in.buttons. Two atomic word writes; the audio
 * ISR applies them to the engine's keys. */
void topo_audio_set_keys(uint32_t notes, uint32_t buttons);
/* Stops the codec (IRQ masked, DMA off). */
void topo_audio_stop(void);
/* The ALNK0 interrupt body (see fm1_alnk0_irq in topo_fm1_audio.c). */
void topo_audio_isr(void);

#endif
