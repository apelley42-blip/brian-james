/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_fm1_audio.h"
#include "fm1_audio.h"
#include "topo_fm1_keys.h"

static int32_t abuf[2u * 2u * TOPO_AUDIO_HALF_FRAMES] __attribute__((aligned(4)));
static topo_engine_t *engine;
/* the key scan writes these two words from the main loop; only the audio ISR reads them and changes the keys */
static volatile uint32_t key_notes, key_buttons;
topo_audio_stats_t topo_audio_stats;

extern void isr_alnk0(void);

void topo_audio_start(topo_engine_t *e) {
    uint32_t i;
    engine = e;
    for (i = 0; i < 2u * 2u * TOPO_AUDIO_HALF_FRAMES; ++i)
        abuf[i] = 0;
    /* the BSP's isr_alnk0 (bsp/chip/fm1_isr.S) calls fm1_alnk0_irq, which calls topo_audio_isr */
    fm1_audio_init(abuf, 2u * TOPO_AUDIO_HALF_FRAMES, isr_alnk0, 3);
}

void topo_audio_set_keys(uint32_t notes, uint32_t buttons) {
    key_notes = notes;
    key_buttons = buttons;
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
        uint32_t t0 = fm1_ticks();
        topo_fm1_sync_keys(&engine->keys, key_notes, key_buttons);   /* the keys change only here, in the ISR */
        topo_engine_render_i24(engine, o, TOPO_AUDIO_HALF_FRAMES);
        uint32_t us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
        topo_audio_stats.halves++;
        topo_audio_stats.last_us = us;
        if (us > topo_audio_stats.max_us)
            topo_audio_stats.max_us = us;
        if (us > TOPO_AUDIO_BUDGET_US)
            topo_audio_stats.overruns++;
        fm1_audio_ack_half();
    }
}

/* The BSP's isr_alnk0 (bsp/chip/fm1_isr.S) saves registers and calls this C body. */
void fm1_alnk0_irq(void) {
    topo_audio_isr();
}
