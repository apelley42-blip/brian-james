/* SPDX-License-Identifier: GPL-3.0-only
 * Brian James for the FM-1 (fm1-base app): the standalone engine, the flat control map and the keys. */
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "topo_engine.h"
#include "topo_fm1_controls.h"
#include "topo_fm1_keys.h"

static topo_engine_t engine;
static topo_fm1_controls_t ctl;

/* the platform's button roles (plat.h B_*, the order of the panel) to Topo's matrix ids (panel.c PANEL_DEFAULT).
 * The standalone's control code works in matrix ids, as the device's input does. */
static const uint8_t BTN_MATRIX[14] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1};

static uint32_t rng(void) {                  /* PROB rolls: xorshift, seeded once */
    static uint32_t s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

int template_ble_off(void) { return 1; }

void app_init(void) {
    topo_engine_init(&engine, rng);
    topo_fm1_controls_init(&ctl);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) {
    (void)master_q12;                        /* the master knob is analogue: not in the map */
    topo_engine_render_i24(&engine, lr, n);
}

void app_panic(void) { }
void app_ui_init(void) { }

void app_frame(void) {
    int32_t enc[TOPO_FM1_ENC_COUNT];
    uint32_t raw = (uint32_t)plat_buttons(), mx = 0;
    uint32_t notes = (uint32_t)plat_keys();
    for (uint32_t r = 0; r < 14; ++r)
        if ((raw >> r) & 1u)
            mx |= 1u << BTN_MATRIX[r];
    for (uint32_t r = 0; r < TOPO_FM1_ENC_COUNT; ++r)   /* the roles match Topo's order: SELECT, ALGO, PRESET, K1..K4 */
        enc[r] = plat_enc((int)r);
    topo_fm1_sync_keys(&engine.keys, notes, mx);
    topo_fm1_controls_update(&engine, &ctl, enc, mx);
}

void app_input_only(void) { app_frame(); }
void app_say(const char *a, const char *b) { (void)a; (void)b; }
int app_file_busy(void) { return 0; }
void app_file_changed(uint32_t obj) { (void)obj; }

/* the host script's checks: the standalone's own state */
int app_expect(const char *what, int *got) {
    if (!strcmp(what, "octave"))
        *got = topo_fm1_octave;
    else if (!strcmp(what, "reverb"))
        *got = engine.reverb_on ? 1 : 0;
    else if (!strcmp(what, "garden"))
        *got = engine.sched.transport_running ? 1 : 0;
    else if (!strcmp(what, "model"))
        *got = (int)ctl.model;
    else if (!strcmp(what, "hold"))
        *got = engine.keys.hold_latched ? 1 : 0;
    else if (!strcmp(what, "feedback"))      /* hundredths */
        *got = (int)(ctl.feedback * 100.0f + 0.5f);
    else if (!strcmp(what, "head"))
        *got = (int)(ctl.head * 100.0f + 0.5f);
    else if (!strncmp(what, "knob", 4))      /* knobN: the drone knob N, hundredths */
        *got = (int)(ctl.knob[atoi(what + 4) - 1] * 100.0f + 0.5f);
    else
        return 0;
    return 1;
}
