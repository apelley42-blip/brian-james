/* SPDX-License-Identifier: GPL-3.0-only
 * The standalone's device entry point for the FM-1. Polls the key matrix and the encoders, maps keys onto the
 * drone chord, KEY HOLD and the octave, applies the flat control map, and reports the audio ISR's timing.
 * Hardware calls come from the BSP (fm1_input.h, fm1_time.h). */
#include "fm1_input.h"
#include "topo_engine.h"
#include "topo_fm1_audio.h"
#include "topo_fm1_controls.h"

/* the engine holds the big buffers (tape, Echoplex, plate, reverb lines): POOL, as Topo keeps its big buffers */
static topo_engine_t engine __attribute__((section(".pool")));
static topo_fm1_controls_t controls;

/* the hardware encoder id of each role in topo_fm1_controls.h, as Topo's panel.c default map (dir +1 on all) */
static const uint8_t ENC_HW[TOPO_FM1_ENC_COUNT] = {0, 1, 6, 2, 3, 4, 5};
static uint32_t engine_rng(void);

int main(void) {
    int32_t enc[TOPO_FM1_ENC_COUNT];
    fm1_input_init();
    topo_engine_init(&engine, engine_rng);
    topo_fm1_controls_init(&controls);
    topo_audio_start(&engine);
    for (;;) {
        fm1_input_scan();
        for (uint32_t r = 0; r < TOPO_FM1_ENC_COUNT; ++r)
            enc[r] = fm1_enc_take(ENC_HW[r]);
        topo_audio_set_keys(fm1_in.notes, fm1_in.buttons);   /* the ISR applies them to the keys */
        topo_fm1_controls_update(&engine, &controls, enc, fm1_in.buttons);
    }
    return 0;
}

/* PROB rolls: the FM-1's own timer counter (TIMER4) is free-running, so its low bits make a cheap roll */
static uint32_t engine_rng(void) {
    static uint32_t s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}
