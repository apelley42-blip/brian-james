/* SPDX-License-Identifier: GPL-3.0-only
 * Brian James for the FM-1 (fm1-base app): the standalone engine, the flat control map and the keys. */
#include "fastmath.h"
#include "app.h"
#include "topo_engine.h"
#include "topo_fm1_controls.h"
#include "topo_fm1_keys.h"

static topo_engine_t engine;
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

/* the saved settings: the octave and the room reverb, kept in the store (OBJ_SETTINGS) across power cycles */
#define SET_MAGIC 0x4A4D5242u          /* 'BRMJ' */
#define SET_VERSION 1u
typedef struct { uint32_t magic, version; int32_t octave; uint32_t reverb_on; } app_settings_t;
static app_settings_t set_last;        /* what the store holds (or was given at boot) */
static uint32_t set_quiet;             /* frames since the last change: save after about 2 s still */

static void settings_now(app_settings_t *s)
{
    s->magic = SET_MAGIC; s->version = SET_VERSION;
    s->octave = topo_fm1_octave; s->reverb_on = engine.reverb_on ? 1u : 0u;
}

void app_init(void) {
    app_settings_t s;
    topo_engine_init(&engine, topo_app_rng);
    topo_fm1_controls_init(&ctl);
    if (plat_store_load(OBJ_SETTINGS, &s, sizeof s) == (int)sizeof s && s.magic == SET_MAGIC && s.version == SET_VERSION) {
        if (s.octave >= -2 && s.octave <= 2) topo_fm1_octave = (int8_t)s.octave;
        engine.reverb_on = s.reverb_on ? true : false;
    }
    settings_now(&set_last);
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

/* the loudest sample of the last block (24-bit), read by the screen */
static volatile int32_t app_peak;

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) {
    uint32_t i;
    int32_t pk = 0, v;
    (void)master_q12;                        /* the master knob is analogue: not in the map */
    topo_engine_render_i24(&engine, lr, n);
    for (i = 0; i < 2u * n; i++) {
        v = lr[i] < 0 ? -lr[i] : lr[i];
        if (v > pk)
            pk = v;
    }
    app_peak = pk;
}

void app_panic(void) { }
static void paint_screen(void);

void app_ui_init(void) { paint_screen(); }

void app_frame(void) {
    /* save the settings once they have been still for about 2 s (a flash write silences the sound: never mid-change) */
    {
        app_settings_t now;
        settings_now(&now);
        if (now.octave != set_last.octave || now.reverb_on != set_last.reverb_on) {
            if (++set_quiet > 120u && plat_store_save(OBJ_SETTINGS, &now, sizeof now) == 0) {
                set_last = now;
                set_quiet = 0;
            }
        } else {
            set_quiet = 0;
        }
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
    topo_fm1_sync_keys(&engine.keys, notes, mx);
    topo_fm1_controls_update(&engine, &ctl, enc, mx);
    if (plat_ms() - last_draw >= 100u) {
        last_draw = plat_ms();
        paint_screen();
    }
}


/* The screen, 240 x 240: the terrain from the garden gate design (a glitched contour map), the hold, the garden
 * parts and the last control turned. Redrawn about five times a second. */
#define MC_OCHRE 56517u

#define MAP_N 28
static float MAP_COS[MAP_N + 1], MAP_SIN[MAP_N + 1], MAP_IRR[MAP_N + 1], MAP_TAIL[MAP_N + 1];
static int map_tables_ready;

/* the circle's points, worked out once: cos and sin of each step, and of three steps (the wobble) */
static void map_tables(void)
{
    uint32_t k;
    if (map_tables_ready)
        return;
    for (k = 0; k <= MAP_N; k++) {
        float th = 6.2831853f * (float)k / (float)MAP_N;
        MAP_COS[k] = fm_cosf(th);
        MAP_SIN[k] = fm_sinf(th);
        /* one irregular outline, shared by every ring: a three-lobed bulge with smaller lobes and a dent, scaled
         * so it never exceeds 1 in size */
        MAP_IRR[k] = (fm_sinf(3.0f * th) + 0.6f * fm_sinf(5.0f * th + 1.3f) + 0.5f * fm_cosf(2.0f * th + 0.7f)) / 2.1f;
        /* a long lobe trailing to the lower-left, as on the steep-slope map: a shared outline that every ring
         * follows, so the rings still nest */
        {
            float t = 0.5f + 0.5f * fm_cosf(th - 2.36f);
            MAP_TAIL[k] = t * t * t - 0.2f;
        }
    }
    map_tables_ready = 1;
}

static void map_ellipse_rot(int32_t cx, int32_t cy, int32_t rx, int32_t ry, float tilt, uint32_t ph, float wob_amp)
{
    uint32_t k;
    int32_t px = 0, py = 0, x, y;
    float ca, sa;
    (void)ph;
    map_tables();
    ca = fm_cosf(tilt);
    sa = fm_sinf(tilt);
    for (k = 0; k <= MAP_N; k++) {
        float wob = (1.0f + wob_amp * MAP_IRR[k]) * (1.0f + 0.35f * MAP_TAIL[k]);
        float ex = (float)rx * wob * MAP_COS[k], ey = (float)ry * wob * MAP_SIN[k];
        x = cx + (int32_t)(ex * ca - ey * sa + (ex >= 0 ? 0.5f : -0.5f));
        y = cy + (int32_t)(ex * sa + ey * ca + (ey >= 0 ? 0.5f : -0.5f));
        if (k > 0 && py >= 24 && py <= 140 && y >= 24 && y <= 140)
            cv_line(px, py, x, y, MC_OCHRE);
        px = x;
        py = y;
    }
}

#define MC_GREEN 10821u
#define MC_RIVER 23770u

static const int32_t TREES[10][2] = {{30, 50}, {44, 120}, {70, 40}, {180, 50}, {210, 84}, {200, 130}, {150, 36}, {96, 128}, {230, 40}, {20, 90}};

/* The terrain (mountain, river, trees) is drawn at three quarters size about the centre (120, 84), which leaves
 * room at the edges of the top band. */
#define TERRAIN_K 0.75f
static int32_t tx_(int32_t x) { return (int32_t)(120.0f + ((float)x - 120.0f) * TERRAIN_K + 0.5f); }
static int32_t ty_(float y) { return (int32_t)(84.0f + (y - 84.0f) * TERRAIN_K + 0.5f); }

static void map_tree(int32_t x, int32_t y)
{
    cv_rect(x, y, 1, 1, MC_GREEN);
    cv_rect(x - 1, y + 1, 3, 1, MC_GREEN);
    cv_rect(x - 2, y + 2, 5, 1, MC_GREEN);
    cv_rect(x, y + 3, 1, 1, MC_GREEN);
}

/* hw: the river's half-width in pixels, 0..3, from the wet send: each line is drawn hw pixels either side of the centre */
static void map_river(float lvl, int32_t hw)
{
    /* the Humber River, traced from the Corner Brook map (Steady Brook and Harrison on the way), in screen
     * pixels already: it runs left to right across the terrain, and sways a pixel or two with the sound */
    /* routed south of the mountain (its outer rings reach about y 126), so the river runs in the valley below it */
    static const int32_t RIVER[12][2] = {{0, 82}, {16, 92}, {28, 104}, {40, 118}, {60, 127}, {90, 130}, {120, 130},
                                         {150, 128}, {175, 120}, {200, 106}, {220, 94}, {239, 86}};
    int32_t px[12], py[12];
    uint32_t n = 0, k;
    int32_t dy;
    for (k = 0; k < 12; k++) {
        px[n] = RIVER[k][0];
        py[n] = RIVER[k][1] + (int32_t)(lvl * 2.0f * fm_sinf((float)RIVER[k][0] * 0.1f) + 0.5f);
        n++;
    }
    for (k = 0; k + 1 < n; k++) {
        for (dy = -hw; dy <= hw; dy++) {
            if (py[k] + dy >= 24 && py[k] + dy <= 140 && py[k + 1] + dy >= 24 && py[k + 1] + dy <= 140)
                cv_line(px[k], py[k] + dy, px[k + 1], py[k + 1] + dy, MC_RIVER);
        }
    }
}

/* The garden's view: wet is the average wet send over the five garden parts (0..1); tree_on says which of the
 * ten trees show. Each part owns two trees: one shows at half density and two at full, none when the part is muted. */
static void garden_view(float *wet, uint8_t tree_on[10])
{
    float sum = 0.0f;
    uint32_t p, t;
    for (p = 1; p <= 5; p++)
        sum += engine.voices.wet[p];
    *wet = sum / 5.0f;
    for (p = 1; p <= 5; p++) {
        uint32_t d = engine.sched.part_density[p];
        uint32_t n = engine.sched.part_on[p] ? (d * 2u + 99u) / 100u : 0u;
        if (n > 2u)
            n = 2u;
        for (t = 0; t < 2; t++)
            tree_on[(p - 1) * 2 + t] = (uint8_t)(t < n ? 1 : 0);
    }
}

/* a long, irregular ridge outline: an ellipse whose edge is pushed in and out by a few harmonics, with its own
 * seed, so each bank hill has a shape of its own rather than an oval */
static void map_blob(int32_t cx, int32_t cy, float rx, float ry, float tilt, float seed, float amp)
{
    uint32_t k;
    int32_t px = 0, py = 0;
    float ca = fm_cosf(tilt), sa = fm_sinf(tilt);
    for (k = 0; k <= MAP_N; k++) {
        float th = 6.2831853f * (float)k / (float)MAP_N;
        float r = 1.0f + amp * (fm_sinf(2.0f * th + seed) + 0.6f * fm_sinf(3.0f * th + 2.0f * seed) +
                               0.4f * fm_sinf(5.0f * th + 3.0f * seed));
        float ex = rx * r * fm_cosf(th), ey = ry * r * fm_sinf(th);
        int32_t x = cx + (int32_t)(ex * ca - ey * sa + (ex >= 0 ? 0.5f : -0.5f));
        int32_t y = cy + (int32_t)(ex * sa + ey * ca + (ey >= 0 ? 0.5f : -0.5f));
        if (k > 0 && py >= 24 && py <= 140 && y >= 24 && y <= 140)
            cv_line(px, py, x, y, MC_OCHRE);
        px = x;
        py = y;
    }
}

/* hills along the river's north bank: one at each bend of the course, in mixed sizes (some much larger), each a
 * long irregular ridge, with a smaller one inside the larger ones */
static void map_banks(void)
{
    static const int32_t BX[7] = {0, 40, 80, 120, 160, 200, 240};
    static const int32_t BY[7] = {130, 118, 126, 112, 120, 100, 108};
    static const float BR[7] = {6.0f, 16.0f, 5.0f, 18.0f, 7.0f, 14.0f, 5.5f};
    uint32_t i;
    for (i = 0; i < 7; i++) {
        float rx = BR[i] * 1.8f * TERRAIN_K;
        float ry = rx * 0.4f;
        int32_t hx = tx_(BX[i]);
        int32_t hy = ty_((float)BY[i]) - (int32_t)(ry + 6.0f);
        float tilt = 0.12f * ((float)i - 3.0f);
        if (hy > 128)
            hy = 128;
        if (hy < 30)
            hy = 30;
        /* leave out a hill that would sit inside the mountain's outline */
        {
            float ex = (float)(hx - 120) / (70.0f + rx), ey = (float)(hy - 84) / (40.0f + ry);
            if (ex * ex + ey * ey < 1.0f)
                continue;
        }
        map_blob(hx, hy, rx, ry, tilt, 1.7f * (float)i, 0.18f);
        if (rx > 12.0f)
            map_blob(hx, hy, rx * 0.5f, ry * 0.5f, tilt, 0.9f * (float)i + 1.0f, 0.18f);
    }
}

static void map_draw(float size, float wob, float lvl, float wet, const uint8_t tree_on[10])
{
    /* one irregular mountain: each contour ring sits a little off the peak and wobbles on its own; the sound
     * swells the rings, lifts the peak and roughens the edges */
    uint32_t j;
    int32_t cx = 120, cy = ty_(84.0f - 6.0f * lvl);
    float tilt = 0.2f * lvl;
    /* twelve contours, closer together near the summit as on a real map; they drift further off the peak and
     * wobble more as they fall, and every fourth one is an index contour, drawn twice to read heavier */
    for (j = 2; j < 7; j++) {
        float fj = (float)j;
        float base = 3.0f + 7.0f * fj + 0.5f * fj * fj;
        int32_t rx = (int32_t)(base * size * TERRAIN_K * 1.0f + 0.5f);
        int32_t ry = (int32_t)((float)rx * 0.72f + 0.5f);
        /* the rings are scaled copies of one shape: same squash, tilt, centre and wobble phase, so each ring stays
         * outside the one inside it. The wobble is a share of the gap to the next ring (0.45 at most), which keeps
         * the rings apart. */
        float gap = (7.5f + fj) * size * TERRAIN_K * 1.0f;
        float w = (0.45f * wob / 0.28f) * gap / (float)rx;
        map_ellipse_rot(cx, cy, rx, ry, tilt, 0u, w);
        if ((j % 3u) == 2u)
            map_ellipse_rot(cx + 1, cy, rx, ry, tilt, 0u, w);
    }
    map_river(lvl, (int32_t)(wet * 3.0f + 0.5f));
    map_banks();
    for (j = 0; j < 10; j++)
        if (tree_on[j])
            map_tree(tx_(TREES[j][0]), ty_((float)TREES[j][1]));
}

/* The garden gate screen on 240 x 240, following the design: the header, the terrain (rows 28 to 136), then the
 * KEY HOLD timer with its bar (y 150 to 176), the three garden parts (y 180 to 214), the voice cells (y 216) and
 * the foot (y 228). The canvas holds 240 x 144 at most, so the screen is painted in two bands; AT turns a screen
 * row into the band's own row. */
static int32_t band_y, band_h;
#define AT(x, y, f, str, c) do { int32_t yy_ = (y) - band_y; \
    if (yy_ >= 0 && yy_ + 11 <= band_h) cv_text((x), yy_, (f), (str), (c)); } while (0)

static void paint_screen(void) {
    static const char *const PART[3] = {"SHIMMER", "LOW ANCHOR", "KALIMBA"};
    static const char *const NOTES[3] = {"E4 G4 A4 1/4", "C2 A1 G1 1/4", "C5 G5 E5 1/8"};
    static uint32_t hold_since;
    static int was_held;
    static const int32_t BAND_Y[2] = {0, 144}, BAND_H[2] = {144, 96};
    static float lvl;
    char t[32];
    uint32_t i, b, now = plat_ms(), secs10, n = 0;
    float peak = (float)app_peak / 8388607.0f;
    lvl = peak > lvl ? peak : lvl * 0.85f;
    if (lvl > 1.0f)
        lvl = 1.0f;
    int held = engine.keys.hold_latched ? 1 : 0, garden = engine.sched.transport_running ? 1 : 0;
    int32_t fill;
    if (held && !was_held)
        hold_since = now;
    was_held = held;
    secs10 = held ? (now - hold_since) / 100u : 0u;
    for (i = 0; i < TOPO_VOICE_SLOTS; i++)
        if (engine.voices.v[i].on)
            n++;
    for (b = 0; b < 2; b++) {
        band_y = BAND_Y[b];
        band_h = BAND_H[b];
        cv_begin(240, (uint32_t)band_h, C_BLACK);
        if (band_y == 0) {
            AT(4, 6, &FONT_B, "BRIAN JAMES", C_WHITE);
            AT(164, 9, &FONT_XS, held ? "HOLD ON" : "HOLD OFF", held ? C_HI : C_GRAY);
            {
                float wet;
                uint8_t tree_on[10];
                garden_view(&wet, tree_on);
                map_draw(0.92f + 0.3f * lvl, 0.08f + 0.2f * lvl, lvl, wet, tree_on);
            }
        } else {
            {
                uint32_t k = put_u(t, secs10 / 10u);
                t[k++] = '.';
                k += put_u(t + k, secs10 % 10u);
                t[k++] = ' '; t[k++] = 's'; t[k] = 0;
            }
            AT(4, 150, &FONT_B, t, C_WHITE);
            AT(110, 156, &FONT_XS, "/ 20 s", C_GRAY);
            fill = (int32_t)(secs10 >= 200u ? 232 : secs10 * 232u / 200u);
            cv_rect(4, 170 - band_y, 232, 6, C_LINE);
            if (fill > 0)
                cv_rect(4, 170 - band_y, fill, 6, C_HI);
            for (i = 0; i < 3; i++) {
                int32_t y = 180 + (int32_t)i * 11;
                /* the FX chord's cursor part gets a '>' and a muted part says MUTED in place of its notes */
                int muted = !engine.sched.part_on[i + 1];
                if (ctl.cursor == i)
                    AT(0, y, &FONT_XS, ">", C_HI);
                AT(8, y, &FONT_XS, PART[i], garden && !muted ? C_HI : C_GRAY);
                AT(120, y, &FONT_XS, muted ? "MUTED" : NOTES[i], muted ? C_GRAY : C_DIM);
            }
            {
                uint32_t k = 0;
                const char *lab = "VOICES ";
                while (*lab) t[k++] = *lab++;
                k += put_u(t + k, n);
                t[k++] = '/';
                k += put_u(t + k, (uint32_t)TOPO_VOICE_SLOTS);
                t[k] = 0;
            }
            AT(4, 216, &FONT_XS, t, C_GRAY);
            for (i = 0; i < TOPO_VOICE_SLOTS && i < 8u; i++)
                cv_rect(92 + (int32_t)i * 18, 217 - band_y, 16, 9, i < n ? C_HI : C_LINE);
            AT(4, 228, &FONT_XS, "DRONE TOPO: silent till hold", C_DIM);
            if (ctl.cursor >= 3) {   /* the cursor is on GLITCH or STRINGS, which have no row of their own */
                int gl = ctl.cursor == 3;
                int muted_cur = !engine.sched.part_on[gl ? TOPO_PART_GLITCH : TOPO_PART_STRINGS];
                const char *s = gl ? (muted_cur ? "> GLITCH MUTED" : "> GLITCH")
                                   : (muted_cur ? "> STRINGS MUTED" : "> STRINGS");
                AT(150, 228, &FONT_XS, s, C_HI);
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
#else
int app_expect(const char *what, int *got) { (void)what; (void)got; return 0; }   /* the host script only */
#endif
