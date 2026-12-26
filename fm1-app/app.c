/* SPDX-License-Identifier: GPL-3.0-only
 * Brian James for the FM-1 (fm1-base app): the standalone engine, the flat control map and the keys. */
#include "fastmath.h"
#include "app.h"
#include "topo_engine.h"
#include "topo_fm1_controls.h"
#include "topo_fm1_keys.h"
#include "topo_sound.h"

static topo_engine_t engine PLAT_POOL;   /* about 230 KB: the echo's tape and the plate are most of it */
static topo_fm1_controls_t ctl;

/* the platform's button roles (plat.h B_*, the order of the panel) to Topo's matrix ids (panel.c PANEL_DEFAULT).
 * The standalone's control code works in matrix ids, as the device's input does. */
static const uint8_t BTN_MATRIX[14] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1};

static uint32_t topo_app_rng(void) {                  /* PROB rolls: xorshift, seeded once */
    static uint32_t s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

int template_ble_off(void) { return 1; }

/* what is kept across power cycles (OBJ_SETTINGS): the octave, the sound as it was, and the four slots */
#define SET_MAGIC 0x4A4D5242u          /* 'BRMJ' */
#define SET_VERSION 4u                 /* 1 held only the octave and the reverb switch; 2 and 3 had shorter sounds */
typedef struct { uint32_t magic, version; int32_t octave; topo_sound_t now, slot[TOPO_SOUND_SLOTS]; } app_settings_t;
_Static_assert(sizeof(app_settings_t) <= PLAT_STORE_MAX && sizeof(topo_sound_t) % 4u == 0u, "the settings fit the store");
static app_settings_t set_now, set_last;   /* as things are, and as the store has them */
static uint32_t set_quiet;                 /* frames of silence and stillness: save after about 2 s */
static int32_t sound_at = -1;              /* the slot last loaded or kept, 4 the start sound, -1 none */
static const char *note_text;              /* a short message in the header, until note_until */
static uint32_t note_until;

static void settings_now(void)
{
    set_now.magic = SET_MAGIC; set_now.version = SET_VERSION;
    set_now.octave = topo_fm1_octave;
    topo_sound_get(&set_now.now, &engine, &ctl);
}

static int settings_changed(void)
{
    const uint32_t *a = (const uint32_t *)&set_now, *b = (const uint32_t *)&set_last;
    for (uint32_t i = 0; i < sizeof set_now / 4u; i++)
        if (a[i] != b[i])
            return 1;
    return 0;
}

static int settings_save(void)
{
    if (plat_store_save(OBJ_SETTINGS, &set_now, sizeof set_now) != 0)
        return 0;
    set_last = set_now;
    return 1;
}

/* the sounds' stations, the four where lines meet, and a terminus for the start sound (> : announced, ui_metro.h) */
static const char *const SOUND_SAY[5] = {">SNOWDON", ">LIONEL-GROULX", ">BERRI-UQAM", ">JEAN-TALON", ">C^OTE-VERTU"};

static void say(const char *text)
{
    note_text = text;
    note_until = plat_ms() + 1500u;
}

/* nothing sounding: a flash write silences the audio, so what was turned is only kept when that cannot be heard */
static int at_rest(void)
{
    for (uint32_t i = 0; i < TOPO_DRONE_VOICES; i++)
        if (engine.drone.v[i].on || engine.drone.v[i].env > 0.0f)
            return 0;
    return !engine.lead.gate && engine.lead.env <= 0.0f && engine.sub_e <= 0.0f && topo_loop_silent(&engine.loop) &&
           engine.rev.frz == TOPO_FREEZE_OFF;
}

void app_init(void) {
    static app_settings_t s;
    int n;
    topo_engine_init(&engine, topo_app_rng);
    topo_fm1_controls_init(&ctl);
    topo_sound_set(&TOPO_SOUND_START, &engine, &ctl);
    for (uint32_t i = 0; i < TOPO_SOUND_SLOTS; i++)
        set_now.slot[i] = TOPO_SOUND_FACTORY[i];
    plat_backlight(PLAT_BACKLIGHT_FULL);
    plat_glow(1);
    n = plat_store_load(OBJ_SETTINGS, &s, sizeof s);
    if (n >= 12 && s.magic == SET_MAGIC && s.octave >= -2 && s.octave <= 2)
        topo_fm1_octave = (int8_t)s.octave;
    if (n == (int)sizeof s && s.magic == SET_MAGIC && s.version == SET_VERSION) {
        topo_sound_set(&s.now, &engine, &ctl);
        for (uint32_t i = 0; i < TOPO_SOUND_SLOTS; i++)
            set_now.slot[i] = s.slot[i];
    }
    /* versions 2 and 3: the same, each sound shorter. They keep their settings; the newer ones are the start sound's */
    if (n >= 12 && s.magic == SET_MAGIC && (s.version == 2u || s.version == 3u)) {
        const uint32_t words = s.version == 2u ? TOPO_SOUND_V2_WORDS : TOPO_SOUND_V3_WORDS;
        const uint32_t *w = (const uint32_t *)&s.now;
        for (uint32_t j = 0; j < 1u + TOPO_SOUND_SLOTS && n == (int)(12u + 5u * 4u * words); j++) {
            topo_sound_t old = TOPO_SOUND_START;
            for (uint32_t i = 0; i < words; i++)
                ((uint32_t *)&old)[i] = w[j * words + i];
            if (j == 0u) topo_sound_set(&old, &engine, &ctl);
            else set_now.slot[j - 1u] = old;
        }
    }
    settings_now();
    set_last = set_now;
}

/* digits of v into d (no terminator); returns how many: the device has no stdio */
static uint32_t put_u(char *d, uint32_t v)
{
    char tmp[12];
    uint32_t n = 0, i;
    do { tmp[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    for (i = 0; i < n; i++) d[i] = tmp[n - 1 - i];
    return n;
}

#ifndef PROBE
#define PROBE 0
#endif
#if PROBE
static uint32_t probe_prev;
static int32_t probe_btn = -1;
static int32_t probe_enc = -1, probe_d;
#endif

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) {
    uint32_t i;
    int64_t g = master_q12 > 4096u ? 4096 : (int64_t)master_q12;   /* MASTER, 0..4096: the output gain */
    topo_engine_render_i24(&engine, lr, n);
    for (i = 0; i < 2u * n; i++)
        lr[i] = (int32_t)(((int64_t)lr[i] * g) / 4096);
}

void app_panic(void) { }
static uint32_t chord_page;            /* ARP is down: the keys choose the pad's chord */
static uint32_t page;                  /* what the knobs are: 0 the pad, 1 (FX held) the lead, 2 (LFO held) motion, 3 (SEQ held) envelopes, 4 (HOME held) tone */


static int frozen(void) { return engine.rev.frz == TOPO_FREEZE_IN || engine.rev.frz == TOPO_FREEZE_HELD; }

#include "ui_metro.h"

void app_ui_init(void) { ui_run(0); }

/* the lit buttons: what is pressed, and what is on (HOLD, FREEZE, one-finger chords, the sound's slot, the loops) */
static void lights(uint32_t raw, uint32_t notes)
{
    static const uint8_t SLOT_BTN[5] = {B_SEL, B_ENV, B_EDIT, B_GLO, B_HOME};
    uint32_t on = raw, st = topo_loop_state(&engine.loop);
    if (engine.keys.hold_latched) on |= 1u << B_ARP;
    if (frozen()) on |= 1u << B_FX;
    if (engine.keys.one_finger) on |= 1u << B_SEQ;
    if (sound_at >= 0) on |= 1u << SLOT_BTN[sound_at];
    if (engine.loop.run == 1u) on |= 1u << B_PLAY;
    if (st == TOPO_LOOP_REC || (st == TOPO_LOOP_ARMED && (plat_ms() / 250u & 1u))) on |= 1u << B_REC;   /* blinks while armed */
    plat_leds(on, notes);
}

void app_frame(void) {
    /* keep what was turned, once the synth has been silent and still for about 2 s */
    settings_now();
    if (settings_changed() && at_rest()) {
        if (++set_quiet > 120u) {
            settings_save();
            set_quiet = 0;
        }
    } else {
        set_quiet = 0;
    }
    int32_t enc[TOPO_FM1_ENC_COUNT];
    uint32_t raw = (uint32_t)plat_buttons(), mx = 0;
    uint32_t notes = (uint32_t)plat_keys();
    for (uint32_t r = 0; r < 14; ++r)
        if ((raw >> r) & 1u)
            mx |= 1u << BTN_MATRIX[r];
    for (uint32_t r = 0; r < TOPO_FM1_ENC_COUNT; ++r)   /* the roles match Topo's order: SELECT, ALGO, PRESET, K1..K4 */
        enc[r] = plat_enc((int)r);
#if PROBE
    {
        uint32_t rising = raw & ~probe_prev;
        for (uint32_t r = 0; r < 14; ++r)
            if ((rising >> r) & 1u) { probe_btn = (int32_t)r; break; }
        probe_prev = raw;
        for (uint32_t r = 0; r < TOPO_FM1_ENC_COUNT; ++r)
            if (enc[r] != 0) { probe_enc = (int32_t)r; probe_d = enc[r]; }
    }
#endif
    topo_fm1_sync_keys(&engine.keys, notes, mx);
    topo_fm1_controls_update(&engine, &ctl, enc, mx);
    page = (mx >> TOPO_FM1_BTN_FX) & 1u ? 1u : (mx >> TOPO_FM1_BTN_LFO) & 1u ? 2u : (mx >> TOPO_FM1_BTN_SEQ) & 1u ? 3u : (mx >> TOPO_FM1_BTN_HOME) & 1u ? 4u : 0u;
    {
        static int was;
        if (frozen() && !was) say("ARR^ET DE SERVICE: FROZEN");
        was = frozen();
    }
    if (engine.loop.full) {
        engine.loop.full = 0u;
        say("3 LOOPS MAX");
    }
    if (page && page != 2u && !ctl.page_used && engine.ms - ctl.page_ms < 180u)
        page = 0;                            /* a quick tap does its one thing without a flash of the page */
    if (ctl.load >= 0) {
        topo_sound_set(ctl.load < (int)TOPO_SOUND_SLOTS ? &set_now.slot[ctl.load] : &TOPO_SOUND_START, &engine, &ctl);
        sound_at = ctl.load;
        ctl.load = -1;
        say(SOUND_SAY[sound_at]);
    }
    if (ctl.save >= 0) {
        settings_now();
        set_now.slot[ctl.save] = set_now.now;
        sound_at = ctl.save;
        say(settings_save() ? "SAVED" : "NOT SAVED");
        ctl.save = -1;
    }
    chord_page = (mx >> TOPO_FM1_HOLD_BUTTON_BIT) & 1u;
    lights(raw, notes);
    {
        static uint32_t was;
        uint32_t used = raw != was && raw;
        was = raw;
        for (uint32_t r = 0; r < TOPO_FM1_ENC_COUNT; ++r)
            used |= enc[r] != 0;
        ui_run(used);
    }
}


void app_input_only(void) { app_frame(); }
void app_say(const char *a, const char *b) { (void)a; (void)b; }
int app_file_busy(void) { return 0; }
void app_file_changed(uint32_t obj) { (void)obj; }

/* the host script's checks: the standalone's own state */
#ifdef PLAT_HOST
int app_expect(const char *what, int *got) {
    if (!strcmp(what, "octave"))
        *got = topo_fm1_octave;
    else if (!strcmp(what, "reverb"))
        *got = engine.reverb_on ? 1 : 0;
    else if (!strcmp(what, "model"))
        *got = (int)ctl.model;
    else if (!strcmp(what, "hold"))
        *got = engine.keys.hold_latched ? 1 : 0;
    else if (!strcmp(what, "feedback"))      /* hundredths */
        *got = (int)(ctl.feedback * 100.0f + 0.5f);
    else if (!strcmp(what, "engine"))
        *got = (int)engine.drone.engine;
    else if (!strcmp(what, "lead"))
        *got = (int)engine.lead.shape;
    else if (!strcmp(what, "loop"))
        *got = (int)topo_loop_state(&engine.loop);
    else if (!strcmp(what, "loops"))
        *got = engine.loop.used;
    else if (!strcmp(what, "freeze"))
        *got = (int)engine.rev.frz;
    else if (!strcmp(what, "onekey"))
        *got = engine.keys.one_finger ? 1 : 0;
    else if (!strcmp(what, "crush"))
        *got = (int)(engine.crush * 100.0f + 0.5f);
    else if (!strcmp(what, "sound"))
        *got = (int)sound_at;
    else if (!strcmp(what, "vibrato"))
        *got = (int)(engine.lead.vib * 100.0f + 0.5f);
    else if (!strcmp(what, "padrel"))
        *got = (int)(engine.drone.rel * 100.0f + 0.5f);
    else if (!strcmp(what, "leadnote"))      /* 0: silent */
        *got = engine.keys.lead_gate ? engine.keys.lead_note : 0;
    else if (!strcmp(what, "chord"))         /* notes in the pad's chord */
        *got = engine.keys.count;
    else if (!strcmp(what, "balance"))
        *got = (int)(engine.balance * 100.0f + 0.5f);
    else if (!strcmp(what, "tape"))
        *got = (int)(engine.tape.amount_t * 100.0f + 0.5f);
    else if (!strcmp(what, "dust"))
        *got = (int)(engine.tape.dust_t * 100.0f + 0.5f);
    else if (!strncmp(what, "knob", 4))      /* knobN: the drone knob N, hundredths */
        *got = (int)(ctl.knob[atoi(what + 4) - 1] * 100.0f + 0.5f);
    else
        return 0;
    return 1;
}
#else
int app_expect(const char *what, int *got) { (void)what; (void)got; return 0; }   /* the host script only */
#endif
