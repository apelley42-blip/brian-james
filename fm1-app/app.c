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
#define SET_VERSION 3u                 /* 1 held only the octave and the reverb switch; 2 had shorter sounds */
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
    return !engine.lead.gate && engine.lead.env <= 0.0f && engine.loop.state != TOPO_LOOP_PLAY &&
           engine.loop.state != TOPO_LOOP_REC && engine.loop.state != TOPO_LOOP_ARMED;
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
    /* version 2: the same, each sound shorter. They keep their settings, and the newer ones are the start sound's */
    if (n == (int)(12u + 5u * 4u * TOPO_SOUND_V2_WORDS) && s.magic == SET_MAGIC && s.version == 2u) {
        const uint32_t *w = (const uint32_t *)&s.now;
        for (uint32_t j = 0; j < 1u + TOPO_SOUND_SLOTS; j++) {
            topo_sound_t old = TOPO_SOUND_START;
            for (uint32_t i = 0; i < TOPO_SOUND_V2_WORDS; i++)
                ((uint32_t *)&old)[i] = w[j * TOPO_SOUND_V2_WORDS + i];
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
static void paint_screen(void);
static uint32_t chord_page;            /* ARP is down: the keys choose the pad's chord */
static uint32_t page;                  /* what the knobs are: 0 the pad, 1 (FX held) the lead, 2 (LFO held) motion, 3 (SEQ held) envelopes */

void app_ui_init(void) { paint_screen(); }

/* the lit buttons: what is pressed, and what is on (HOLD, the reverb, the sound's slot, the loop) */
static void lights(uint32_t raw, uint32_t notes)
{
    static const uint8_t SLOT_BTN[5] = {B_SEL, B_ENV, B_EDIT, B_GLO, B_HOME};
    uint32_t on = raw, st = engine.loop.state;
    if (engine.keys.hold_latched) on |= 1u << B_ARP;
    if (engine.reverb_on) on |= 1u << B_FX;
    if (sound_at >= 0) on |= 1u << SLOT_BTN[sound_at];
    if (st == TOPO_LOOP_PLAY) on |= 1u << B_PLAY;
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
    static uint32_t last_draw;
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
    page = (mx >> TOPO_FM1_BTN_FX) & 1u ? 1u : (mx >> TOPO_FM1_BTN_LFO) & 1u ? 2u : (mx >> TOPO_FM1_BTN_SEQ) & 1u ? 3u : 0u;
    if (ctl.load >= 0) {
        topo_sound_set(ctl.load < (int)TOPO_SOUND_SLOTS ? &set_now.slot[ctl.load] : &TOPO_SOUND_START, &engine, &ctl);
        sound_at = ctl.load;
        ctl.load = -1;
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
    if (plat_ms() - last_draw >= 100u) {
        last_draw = plat_ms();
        paint_screen();
    }
}


/* The screen, 240 x 240: the title and KEY HOLD, then every setting that can be turned, all in the palette's amber.
 * The canvas holds 240 x 144 at most, so it is painted in two bands; AT turns a screen row into the band's own row
 * and skips text that is not wholly in the band (keep text clear of row 144). */
static int32_t band_y, band_h;
#define AT(x, y, f, str, c) do { int32_t yy_ = (y) - band_y; \
    if (yy_ >= 0 && yy_ + 16 <= band_h) cv_text((x), yy_, (f), (str), (c)); } while (0)

/* the drone's engine names, in the order of topo_drone_engine_t */
static const char *const ENGINE_NAME[11] = {"PD HYBRID", "TAPE ORGAN", "SOFT TRI", "FM GLASS", "DUAL SAW", "SPECTRAL",
                                            "PROPHET", "OB PAD", "SOLINA", "VOX CHOIR", "MONO SUB"};

static uint32_t put_s(char *d, const char *s)
{
    uint32_t n = 0;
    while (s[n]) { d[n] = s[n]; n++; }
    return n;
}

static void row(int32_t y, const char *name, const char *value)
{
    AT(4, y + 1, &FONT_XS, name, C_HI);
    AT(84, y, &FONT_B, value, C_HI);
}

/* two short settings on one line */
static void half(int32_t x, int32_t y, const char *name, float v)
{
    char t[12];
    uint32_t k = 0;
    if (v < 0.0f) { t[k++] = '-'; v = -v; }
    k += put_u(t + k, (uint32_t)(v + 0.5f));
    t[k] = 0;
    AT(x, y + 1, &FONT_XS, name, C_HI);
    AT(x + (x < 100 ? 80 : 56), y, &FONT_B, t, C_HI);
}

static void paint_screen(void) {
    static const int32_t BAND_Y[2] = {0, 144}, BAND_H[2] = {144, 96};
    static const char *const KNOB[4][4] = {{"DETUNE", "WARBLE", "FILTER", "CHORUS"}, {"CUTOFF", "RESO", "GLIDE", "DECAY"},
                                           {"SPEED", "DEPTH", "DELAY", "BALANCE"}, {"PAD ATT", "PAD REL", "LEAD ATT", "LEAD REL"}};
    static const char *const PAGE[4] = {"PAD KNOBS", "LEAD KNOBS", "SWEEP, ECHO, MIX", "ATTACK, RELEASE"};
    static const char *const MODEL[TOPO_REVERB_COUNT] = {"ROOM", "SPRING", "PLATE"};
    static const char *const SOUND[5] = {"SOUND 1", "SOUND 2", "SOUND 3", "SOUND 4", "START"};
    static const char *const LOOP[5] = {"EMPTY", "STOPPED", "PLAY A NOTE", "REC", "PLAYING"};   /* armed without HOLD: no lead */
    const float motion[4] = {engine.sweep_rate, engine.sweep_depth, engine.echo_time, engine.balance};
    const float envs[4] = {engine.drone.att, engine.drone.rel, engine.lead.att, engine.lead.rel};
    const float *kv = page == 3u ? envs : page == 1u ? engine.lead.param : page == 2u ? motion : ctl.knob;
    char t[32];
    uint32_t i, b, k, st = engine.loop.state;
    int held = engine.keys.hold_latched ? 1 : 0;
    const char *head = note_text && (int32_t)(note_until - plat_ms()) > 0 ? note_text : sound_at >= 0 ? SOUND[sound_at] : "";
    for (b = 0; b < 2; b++) {
        band_y = BAND_Y[b];
        band_h = BAND_H[b];
        cv_begin(240, (uint32_t)band_h, C_BLACK);
#if PROBE
        k = put_s(t, "BTN ");
        k += probe_btn < 0 ? put_s(t + k, "-") : put_u(t + k, (uint32_t)probe_btn);
        k += put_s(t + k, " ENC ");
        k += probe_enc < 0 ? put_s(t + k, "-") : put_u(t + k, (uint32_t)probe_enc);
        t[k] = 0;
        AT(4, 6, &FONT_B, t, C_HI);
#else
        AT(4, 6, &FONT_B, "v1", C_WHITE);
        AT(84, 7, &FONT_XS, head, C_HI);
#endif
        AT(174, 7, &FONT_XS, held && chord_page ? "CHORD" : held ? "HOLD ON" : "HOLD OFF", held ? C_HI : C_GRAY);
        AT(4, 34, &FONT_XS, "PAD", C_HI);
        AT(84, 28, &FONT_M, ENGINE_NAME[engine.drone.engine], C_HI);
        AT(4, 60, &FONT_XS, "LEAD", C_HI);
        AT(84, 54, &FONT_M, topo_lead_shape_name(engine.lead.shape), C_HI);
        row(84, "REVERB", engine.reverb_on ? MODEL[ctl.model % TOPO_REVERB_COUNT] : "OFF");
        half(4, 104, "ECHO", ctl.feedback * 100.0f);
        half(134, 104, "OCTAVE", (float)topo_fm1_octave);
        half(4, 124, "TAPE", engine.tape.amount_t * 100.0f);
        half(134, 124, "DUST", engine.tape.dust_t * 100.0f);
        AT(4, 148, &FONT_XS, PAGE[page], C_GRAY);
        if (page == 1u) {                         /* the audio load, and the blocks that came late since power-on */
            k = put_s(t, "CPU "); k += put_u(t + k, plat_cpu_pct());
            k += put_s(t + k, "  LATE "); k += put_u(t + k, plat_xruns()); t[k] = 0;
            AT(134, 148, &FONT_XS, t, C_GRAY);
        }
        for (i = 0; i < 4; i++) {                 /* the four knobs side by side, as on the panel */
            int32_t x = 4 + (int32_t)i * 60;
            AT(x, 167, &FONT_XS, KNOB[page][i], C_HI);
            if (page == 2u && i == 2u) {          /* the echo's time in seconds */
                uint32_t d = (uint32_t)(topo_engine_echo_secs(&engine) * 10.0f + 0.5f);
                k = put_u(t, d / 10u); t[k++] = '.'; k += put_u(t + k, d % 10u); t[k++] = 's';
            } else {
                k = put_u(t, (uint32_t)(kv[i] * 100.0f + 0.5f));
            }
            t[k] = 0;
            AT(x, 183, &FONT_B, t, C_HI);
            if (band_y) {
                cv_rect(x, 202 - band_y, 50, 4, C_LINE);
                cv_rect(x, 202 - band_y, (int32_t)(kv[i] * 50.0f + 0.5f), 4, C_HI);
            }
        }
        if (page == 2u) {
            half(134, 146, "VIBRATO", engine.lead.vib * 100.0f);
            half(4, 216, "LOOP LVL", engine.loop.level * 100.0f);
            half(134, 216, "WEAR", engine.loop.wear * 100.0f);
        } else {
            row(216, "LOOP", st == TOPO_LOOP_ARMED && !held ? "TURN HOLD ON" : LOOP[st % 5u]);
            if (st == TOPO_LOOP_REC || st == TOPO_LOOP_PLAY) {      /* where it is, in seconds */
                k = put_u(t, engine.loop.pos / 1000u);
                if (st == TOPO_LOOP_PLAY) { k += put_s(t + k, " / "); k += put_u(t + k, (engine.loop.len + 500u) / 1000u); }
                k += put_s(t + k, " s"); t[k] = 0;
                AT(174, 217, &FONT_XS, t, C_GRAY);
            }
        }
        cv_blit(0, (uint32_t)band_y);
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
        *got = (int)engine.loop.state;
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
