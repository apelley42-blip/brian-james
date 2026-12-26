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
    CHECK(c.knob[0] == engine.drone.detune && c.knob[1] == engine.drone.warb && c.knob[2] == engine.drone.flt &&
          c.knob[3] == engine.drone.chor && c.feedback == engine.echo.fb, "the knobs start where the sound is");

    /* SELECT toggles the reverb model on each detent */
    none(enc); enc[TOPO_FM1_ENC_SELECT] = 1;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.model == TOPO_REVERB_SPRING, "SELECT: first detent gives SPRING");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.model == TOPO_REVERB_PLATE, "SELECT: second detent gives PLATE");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(!engine.reverb_on, "SELECT: third detent gives OFF");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.reverb_on && c.model == TOPO_REVERB_ROOM && engine.rev.model == TOPO_REVERB_ROOM, "SELECT: then ROOM");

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

    /* PRESETS steps the drone engine and clamps to the last of the 11 */
    none(enc); enc[TOPO_FM1_ENC_PRESET] = 1000;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK((int)engine.drone.engine == (int)TOPO_DRONE_COUNT - 1, "PRESETS: clamps at the last engine");
    none(enc); enc[TOPO_FM1_ENC_PRESET] = -1000;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.drone.engine == TOPO_DRONE_PD_HYBRID, "PRESETS: clamps at the first engine");

    /* KNOB 1-4: each knob moves by 1/64 and clamps 0..1 */
    none(enc); enc[TOPO_FM1_ENC_K3] = 64;
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(fabsf(c.knob[2] - 1.0f) < 1e-6f, "K3: 64 detents reach 1");
    CHECK(fabsf(c.knob[0] - engine.drone.detune) < 1e-6f, "K1 untouched by K3");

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

    /* FX tapped is FREEZE */
    topo_fm1_controls_update(&engine, &c, enc, 0);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
    CHECK(engine.rev.frz == TOPO_FREEZE_OFF, "FX: press alone does nothing");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.rev.frz == TOPO_FREEZE_IN, "FX: a tap freezes");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.rev.frz == TOPO_FREEZE_FADE, "FX: a second tap lets go");

    /* the FX page edits the lead, the tape and the dust, leaves the pad and the echo alone, and keeps the reverb */
    {
        float k0 = c.knob[0], fb = c.feedback, cut = engine.lead.param[TOPO_LEAD_CUTOFF], tape = engine.tape.amount_t;
        topo_drone_engine_t pad = engine.drone.engine;
        uint32_t model = c.model;
        none(enc);
        topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
        for (int i = 0; i < TOPO_FM1_ENC_COUNT; i++) enc[i] = 1;
        topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
        none(enc);
        topo_fm1_controls_update(&engine, &c, enc, 0);
        CHECK(engine.lead.shape == TOPO_LEAD_SAW && engine.lead.param[TOPO_LEAD_CUTOFF] > cut, "FX page: lead");
        CHECK(engine.tape.amount_t > tape && engine.tape.dust_t > 0.0f, "FX page: tape and dust");
        CHECK(c.knob[0] == k0 && c.feedback == fb && engine.drone.engine == pad && c.model == model, "FX page: pad untouched");
        CHECK(engine.rev.frz == TOPO_FREEZE_FADE, "FX page: a turn is not a tap");
        enc[TOPO_FM1_ENC_SELECT] = -2;
        topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
        CHECK(engine.lead.shape == TOPO_LEAD_COUNT - 1, "FX page: the lead sound wraps backwards");
    }

    /* holding FX just to look does nothing */
    {
        none(enc);
        topo_fm1_controls_update(&engine, &c, enc, 0);
        topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_FX);
        engine.ms += 1000u;
        topo_fm1_controls_update(&engine, &c, enc, 0);
        CHECK(engine.rev.frz == TOPO_FREEZE_FADE, "FX: a long hold is not a tap");
    }

    /* the LFO page, the slots and HOME */
    none(enc);
    enc[TOPO_FM1_ENC_K4] = 8; enc[TOPO_FM1_ENC_PRESET] = 1;
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_LFO);
    CHECK(fabsf(engine.balance - 0.625f) < 1e-4f && fabsf(engine.loop.wear - 0.37f) < 1e-4f, "LFO page: balance and wear");
    none(enc);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.load == -1 && c.save == -1, "no sound asked for yet");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_EDIT);
    CHECK(c.load == 2 && c.save == -1, "EDIT: loads the third sound");
    c.load = -1;
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_SAVE);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_SAVE | 1u << TOPO_FM1_BTN_GLO);
    CHECK(c.load == -1 && c.save == 3, "SAVE and GLO: keeps the fourth sound");

    /* HOME: a tap asks for the start sound, held it is the tone page */
    topo_fm1_controls_update(&engine, &c, enc, 0);
    c.save = -1;
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_HOME);
    enc[TOPO_FM1_ENC_K1] = 32; enc[TOPO_FM1_ENC_K2] = 16;
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_HOME);
    none(enc);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.crush == 0.5f && engine.sub == 0.25f && c.load == -1, "HOME page: crush and sub");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_HOME);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(c.load == 4, "HOME: a tap asks for the start sound");

    /* the loop buttons and their held meanings */
    engine.loop.req_rec = engine.loop.req_play = 0;
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_LFO);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_LFO | 1u << TOPO_FM1_BTN_REC | 1u << TOPO_FM1_BTN_PLAY);
    CHECK(engine.loop.reverse && engine.loop.half && !engine.loop.req_rec && !engine.loop.req_play, "LFO: reverse and half speed");
    topo_fm1_controls_update(&engine, &c, enc, 0);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_SEQ);
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_SEQ | 1u << TOPO_FM1_BTN_REC);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.loop.req_undo && !engine.loop.req_rec && !engine.keys.one_finger, "SEQ and REC: the newest loop goes, no tap");
    topo_fm1_controls_update(&engine, &c, enc, 1u << TOPO_FM1_BTN_SEQ);
    topo_fm1_controls_update(&engine, &c, enc, 0);
    CHECK(engine.keys.one_finger, "SEQ: a tap turns one-finger chords on");

    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("controls: all checks passed\n");
    return 0;
}
