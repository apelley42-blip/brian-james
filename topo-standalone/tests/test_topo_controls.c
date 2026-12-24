/* Host tests for the flat FM-1 control map (topo_fm1_controls.c). */
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "topo_engine.h"
#include "topo_fm1_controls.h"

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
static uint32_t rng(void) { static uint32_t s = 1; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static void none(int32_t enc[TOPO_FM1_ENC_COUNT]) { for (int i = 0; i < TOPO_FM1_ENC_COUNT; i++) enc[i] = 0; }

static topo_engine_t engine;
static topo_fm1_controls_t c;

int main(void) {
    int32_t enc[TOPO_FM1_ENC_COUNT];
    topo_engine_init(&engine, rng);
    topo_fm1_controls_init(&c);
    topo_fm1_octave = 0;

    /* SELECT toggles the reverb model on each detent */
    none(enc); enc[TOPO_FM1_ENC_SELECT] = 1;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.model == TOPO_REVERB_SPRING, "SELECT: first detent gives SPRING");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.model == TOPO_REVERB_ROOM, "SELECT: second detent gives ROOM");

    /* ALGORITHM steps feedback by 0.02 and clamps at 0.9 */
    none(enc); enc[TOPO_FM1_ENC_ALGO] = 1;
    float f0 = c.feedback;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(fabsf(c.feedback - (f0 + 0.02f)) < 1e-6f, "ALGORITHM: one detent adds 0.02");
    enc[TOPO_FM1_ENC_ALGO] = 100;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(fabsf(c.feedback - 0.9f) < 1e-6f, "ALGORITHM: clamps at 0.9");
    enc[TOPO_FM1_ENC_ALGO] = -200;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.feedback >= 0.0f && c.feedback < 0.01f, "ALGORITHM: clamps at 0");

    /* PRESETS steps the echo head and clamps 0..1 */
    none(enc); enc[TOPO_FM1_ENC_PRESET] = 1000;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(fabsf(c.head - 1.0f) < 1e-6f, "PRESETS: clamps at 1");

    /* KNOB 1-4: each knob moves by 1/64 and clamps 0..1 */
    none(enc); enc[TOPO_FM1_ENC_K3] = 64;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(fabsf(c.knob[2] - 1.0f) < 1e-6f, "K3: 64 detents reach 1");
    CHECK(fabsf(c.knob[0] - 0.5f) < 1e-6f, "K1 untouched by K3");

    /* OCT-/OCT+ are edges, limited to -2..+2 */
    none(enc);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_OCTDN);
    CHECK(topo_fm1_octave == -1, "OCT-: one press gives -1");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_OCTDN);
    CHECK(topo_fm1_octave == -1, "OCT-: holding the button does not repeat");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_OCTDN);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_OCTDN);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(topo_fm1_octave == -2, "OCT-: stops at -2");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_OCTUP);
    CHECK(topo_fm1_octave == -1, "OCT+: back to -1");

    /* FX toggles the reverb on release, a tap only */
    CHECK(engine.reverb_on, "FX: reverb starts on");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
    CHECK(engine.reverb_on, "FX: press alone does nothing");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
    CHECK(engine.reverb_on, "FX: holding does nothing");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(!engine.reverb_on, "FX: release turns reverb off");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.reverb_on, "FX: second tap turns reverb back on");

    /* PLAY toggles the garden on a press */
    CHECK(!engine.sched.transport_running, "PLAY: garden starts stopped");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_PLAY);
    CHECK(engine.sched.transport_running, "PLAY: press starts the garden");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_PLAY);
    CHECK(!engine.sched.transport_running, "PLAY: second press stops the garden");

    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("controls: all checks passed\n");
    return 0;
}
