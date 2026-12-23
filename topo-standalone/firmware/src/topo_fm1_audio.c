/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_fm1_audio.h"
#include "fm1_audio.h"

static int32_t abuf[2u * 2u * TOPO_AUDIO_HALF_FRAMES] __attribute__((aligned(4)));
static topo_engine_t *engine;

extern void isr_alnk0(void);

void topo_audio_start(topo_engine_t *e) {
    uint32_t i;
    engine = e;
    for (i = 0; i < 2u * 2u * TOPO_AUDIO_HALF_FRAMES; ++i)
        abuf[i] = 0;
    /* the BSP's isr_alnk0 (bsp/chip/fm1_isr.S) calls fm1_alnk0_irq, which calls topo_audio_isr */
    fm1_audio_init(abuf, 2u * TOPO_AUDIO_HALF_FRAMES, isr_alnk0, 3);
}

void topo_audio_stop(void) {
    fm1_audio_stop();
}

void topo_audio_isr(void) {
    uint8_t p = fm1_audio_pending();
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half();
        int32_t *o = &abuf[half * 2u * TOPO_AUDIO_HALF_FRAMES];
        topo_engine_render_i24(engine, o, TOPO_AUDIO_HALF_FRAMES);
        fm1_audio_ack_half();
    }
}

/* The BSP's isr_alnk0 (bsp/chip/fm1_isr.S) saves registers and calls this C body. */
void fm1_alnk0_irq(void) {
    topo_audio_isr();
}
