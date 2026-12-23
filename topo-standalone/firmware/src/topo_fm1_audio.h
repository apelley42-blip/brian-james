/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1 audio glue for the standalone: a half-buffer DMA ISR (ALNK0 -> codec) that renders the engine into the
 * free half. Uses the same codec calls as Topo (bsp/boards/fm1/fm1_audio.h). */
#ifndef TOPO_FM1_AUDIO_H
#define TOPO_FM1_AUDIO_H

#include "topo_engine.h"

#define TOPO_AUDIO_HALF_FRAMES 128u   /* 2.9 ms at 44.1 kHz, as Topo's half buffer */

/* Points the ISR at the engine and starts the codec. Call once after topo_engine_init. */
void topo_audio_start(topo_engine_t *e);
/* Stops the codec (IRQ masked, DMA off). */
void topo_audio_stop(void);
/* The ALNK0 interrupt body. The ALNK0 vector in the BSP's isr_alnk0 calls this. */
void topo_audio_isr(void);

#endif
