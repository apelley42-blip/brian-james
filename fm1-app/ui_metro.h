/* SPDX-License-Identifier: GPL-3.0-only
 * The screen, 240 x 240, after the Montreal metro: its four line colours and numbers, and its station names. The layout
 * is this synth's own; it is not a map of the network and has nothing to do with its operator.
 *   the sign    at rest: the pad on line 2, the lead on line 1, which of them the keys play, and the pad's knobs
 *   a line      while FX, LFO, SEQ or HOME is held: four knobs as four rides along that page's line
 *   the loops   while loops play or record: a ring for each, a stop for each note and a train where it is
 *   the map     for two seconds after power-on: how the sound travels
 * Included by app.c, after its settings code. */
#include "topo_lut.h"
#include "fastmath.h"

#define M_ORANGE RGB(243, 130, 32)
#define M_GREEN RGB(0, 172, 88)
#define M_YELLOW RGB(255, 217, 0)
#define M_BLUE RGB(20, 146, 220)
#define M_TRACK RGB(52, 52, 60)

/* a mark before a letter is its accent: ^ circumflex, ~ acute, ` grave (the font has plain letters only) */
static const char *const ST_ORANGE[] = {"C^OTE-VERTU", "DU COLL`EGE", "DE LA SAVANE", "NAMUR", "PLAMONDON", "C^OTE-STE-CATHERINE",
    "SNOWDON", "VILLA-MARIA", "VEND^OME", "PLACE-ST-HENRI", "LIONEL-GROULX", "GEORGES-VANIER", "LUCIEN-L'ALLIER", "BONAVENTURE",
    "SQUARE-VICTORIA", "PLACE-D'ARMES", "CHAMP-DE-MARS", "BERRI-UQAM", "SHERBROOKE", "MONT-ROYAL", "LAURIER", "ROSEMONT", "BEAUBIEN",
    "JEAN-TALON", "JARRY", "CR~EMAZIE", "SAUV~E", "HENRI-BOURASSA", "CARTIER", "DE LA CONCORDE", "MONTMORENCY"};
static const char *const ST_GREEN[] = {"ANGRIGNON", "MONK", "JOLICOEUR", "VERDUN", "DE L'~EGLISE", "LASALLE", "CHARLEVOIX",
    "LIONEL-GROULX", "ATWATER", "GUY-CONCORDIA", "PEEL", "MCGILL", "PLACE-DES-ARTS", "SAINT-LAURENT", "BERRI-UQAM", "BEAUDRY", "PAPINEAU",
    "FRONTENAC", "PR~EFONTAINE", "JOLIETTE", "PIE-IX", "VIAU", "ASSOMPTION", "CADILLAC", "LANGELIER", "RADISSON", "HONOR~E-BEAUGRAND"};
static const char *const ST_BLUE[] = {"SNOWDON", "C^OTE-DES-NEIGES", "U. DE MONTR~EAL", "~E.-MONTPETIT", "OUTREMONT", "ACADIE", "PARC",
    "DE CASTELNAU", "JEAN-TALON", "FABRE", "D'IBERVILLE", "SAINT-MICHEL"};
static const char *const ST_YELLOW[] = {"BERRI-UQAM", "JEAN-DRAPEAU", "LONGUEUIL"};
/* the four stations where lines meet: the four sounds, and the stops of the page that has no line of its own */
static const char *const ST_MEET[] = {"SNOWDON", "LIONEL-GROULX", "BERRI-UQAM", "JEAN-TALON"};

typedef struct { const char *no, *title, *to; uint16_t c; const char *const *st; uint32_t n; const char *knob[4]; } metro_line_t;
static const metro_line_t LINE[5] = {
    {"2", "PAD", "MONTMORENCY", M_ORANGE, ST_ORANGE, 31, {"DETUNE", "WARBLE", "FILTER", "CHORUS"}},
    {"1", "LEAD", "ANGRIGNON", M_GREEN, ST_GREEN, 27, {"CUTOFF", "RESO", "GLIDE", "DECAY"}},
    {"5", "MOTION", "SAINT-MICHEL", M_BLUE, ST_BLUE, 12, {"SWEEP SPEED", "SWEEP DEPTH", "ECHO TIME", "PAD / LEAD"}},
    {"4", "SHAPE", "LONGUEUIL", M_YELLOW, ST_YELLOW, 3, {"PAD ATTACK", "PAD RELEASE", "LEAD ATTACK", "LEAD RELEASE"}},
    {"", "TONE", "CORRESPONDANCE", 0xFFFFu, ST_MEET, 4, {"CRUSH", "SUB", "TUNING", "FREEZE"}},
};
static const uint16_t LOOP_C[TOPO_LOOPS] = {M_ORANGE, M_GREEN, M_BLUE};

static const char *const ENGINE_NAME[11] = {"PD HYBRID", "TAPE ORGAN", "SOFT TRI", "FM GLASS", "DUAL SAW", "SPECTRAL",
                                            "PROPHET", "OB PAD", "SOLINA", "VOX CHOIR", "MONO SUB"};

/* ---- drawing, in screen rows: the canvas is one of two bands, and everything is clipped to it ---- */
static int32_t band_y;

static void mix(int32_t x, int32_t y, uint16_t c, float a)
{
    y -= band_y;
    if (a <= 0.0f || (uint32_t)x >= cv_w || (uint32_t)y >= cv_h)
        return;
    uint16_t *p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    uint32_t k = a >= 1.0f ? 32u : (uint32_t)(a * 32.0f), o = swap16(*p);
    uint32_t r = ((uint32_t)(c >> 11) * k + (o >> 11) * (32u - k)) >> 5;
    uint32_t g = ((uint32_t)(c >> 5 & 63u) * k + (o >> 5 & 63u) * (32u - k)) >> 5;
    uint32_t b = ((uint32_t)(c & 31u) * k + (o & 31u) * (32u - k)) >> 5;
    *p = swap16(r << 11 | g << 5 | b);
}

static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { cv_rect(x, y - band_y, w, h, c); }

/* a part of a ring about cx, cy, from radius r0 to r1 (r0 0: a disc), in the box x0..x1, y0..y1, with soft edges */
static void ring_in(float cx, float cy, float r0, float r1, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    if (y1 < band_y || y0 >= band_y + (int32_t)cv_h)
        return;
    for (int32_t y = y0; y <= y1; y++)
        for (int32_t x = x0; x <= x1; x++) {
            float dx = (float)x - cx, dy = (float)y - cy, d = fm_sqrtf(dx * dx + dy * dy), a = r1 + 0.5f - d;
            if (r0 > 0.0f && d - r0 + 0.5f < a) a = d - r0 + 0.5f;
            mix(x, y, c, a);
        }
}

static void disc(float cx, float cy, float r, uint16_t c)
{
    ring_in(cx, cy, 0.0f, r, (int32_t)(cx - r - 1.0f), (int32_t)(cy - r - 1.0f), (int32_t)(cx + r + 2.0f), (int32_t)(cy + r + 2.0f), c);
}

/* a thick line with round ends, at any angle */
static void rail(float x0, float y0, float x1, float y1, float r, uint16_t c)
{
    float vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
    int32_t ax = (int32_t)(fm_minf(x0, x1) - r - 1.0f), bx = (int32_t)(fm_maxf(x0, x1) + r + 2.0f);
    int32_t ay = (int32_t)(fm_minf(y0, y1) - r - 1.0f), by = (int32_t)(fm_maxf(y0, y1) + r + 2.0f);
    if (ay < band_y) ay = band_y;
    if (by >= band_y + (int32_t)cv_h) by = band_y + (int32_t)cv_h - 1;
    for (int32_t y = ay; y <= by; y++)
        for (int32_t x = ax; x <= bx; x++) {
            float px = (float)x - x0, py = (float)y - y0, u = l2 > 0.0f ? (px * vx + py * vy) / l2 : 0.0f;
            u = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
            px -= u * vx; py -= u * vy;
            float q = px * px + py * py;
            if (q < (r + 1.0f) * (r + 1.0f))
                mix(x, y, c, r + 0.5f - fm_sqrtf(q));
        }
}

/* text with its accents; returns the end x */
static int32_t say_at(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    char one[2] = {0, 0};
    for (; *s; s++) {
        char m = 0;
        if ((*s == '^' || *s == '~' || *s == '`') && s[1])
            m = *s++;
        one[0] = *s;
        int32_t w = text_w(f, one), mx = x + w / 2, top = y;
        cv_text(x, y - band_y, f, one, c);
        if (m == '^')
            for (int32_t i = 0; i < 3; i++) { mix(mx - i, top + i, c, 1.0f); mix(mx + i, top + i, c, 1.0f); mix(mx - i - 1, top + i, c, 0.4f); mix(mx + i + 1, top + i, c, 0.4f); }
        else if (m)
            for (int32_t i = 0; i < 3; i++) { int32_t ax = mx + (m == '~' ? 1 - i : i - 1); mix(ax, top + i, c, 1.0f); mix(ax + 1, top + i, c, 0.6f); }
        x += w;
    }
    return x;
}

static int32_t say_w(const felucca_font_t *f, const char *s)
{
    char one[2] = {0, 0};
    int32_t w = 0;
    for (; *s; s++)
        if (*s != '^' && *s != '~' && *s != '`') { one[0] = *s; w += text_w(f, one); }
    return w;
}

static void say_right(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { say_at(x - say_w(f, s), y, f, s, c); }

static uint32_t put_s(char *d, const char *s)
{
    uint32_t n = 0;
    while (s[n]) { d[n] = s[n]; n++; }
    d[n] = 0;
    return n;
}

static uint32_t put_n(char *d, int32_t v)
{
    uint32_t k = 0;
    if (v < 0) { d[k++] = '-'; v = -v; }
    k += put_u(d + k, (uint32_t)v);
    d[k] = 0;
    return k;
}

static void number(char *t, float v) { put_n(t, (int32_t)(v * 100.0f + 0.5f)); }

static void bullet(int32_t x, int32_t y, int32_t r, const char *no, uint16_t c)
{
    disc((float)x, (float)y, (float)r, c);
    if (r > 11)
        say_at(x - say_w(&FONT_M, no) / 2, y - 12, &FONT_M, no, C_BLACK);
    else
        say_at(x - say_w(&FONT_B, no) / 2, y - 8, &FONT_B, no, C_BLACK);
}

/* ---- what is shown: gathered once, so the screen is only painted when some of it has changed ---- */
enum { UI_MAP, UI_SIGN, UI_LINE, UI_LOOPS };
typedef struct {
    uint32_t view, page;
    int32_t knob[4], extra[3], at_map, slide;
    int32_t pad, lead, model, on, echo, tape, dust, octave, hold, chord, frozen, one, sound;
    int32_t loop, used, half, rev, secs, train[TOPO_LOOPS], cpu, late;
    const char *note;
} ui_t;
static ui_t ui, ui_was;
static uint32_t ui_todo;              /* bands still to paint: bit 0 the upper, bit 1 the lower */
static uint32_t ui_touch;             /* when a button or knob was last used: the sign comes back over the loops */

static const char *line_station(const metro_line_t *m, float v)
{
    uint32_t i = (uint32_t)(v * (float)(m->n - 1u) + 0.5f);
    return m->st[i < m->n ? i : m->n - 1u];
}

static const float *page_values(uint32_t p, float v[4])
{
    const float a[5][4] = {
        {ctl.knob[0], ctl.knob[1], ctl.knob[2], ctl.knob[3]},
        {engine.lead.param[0], engine.lead.param[1], engine.lead.param[2], engine.lead.param[3]},
        {engine.sweep_rate, engine.sweep_depth, engine.echo_time, engine.balance},
        {engine.drone.att, engine.drone.rel, engine.lead.att, engine.lead.rel},
        {engine.crush, engine.sub, engine.lead.slop, engine.freeze_level}};
    for (uint32_t i = 0; i < 4u; i++) v[i] = a[p][i];
    return v;
}

static const char *const MODEL[TOPO_REVERB_COUNT] = {"ROOM", "SPRING", "PLATE"};

/* the sign's middle band, or a message over it: it slides in from the right */
static void sign_band(void)
{
    const uint16_t c = ui.hold && !ui.chord ? M_GREEN : M_ORANGE;
    if (ui.note) {
        int32_t dx = ui.slide * 40;
        box(0, 98, 240, 24, C_WHITE);
        if (ui.note[0] == '>') {                       /* a station: announced as on the train */
            say_at(8 + dx, 103, &FONT_XS, "PROCHAINE STATION", C_BLACK);
            say_right(234 + dx, 102, &FONT_B, ui.note + 1, C_BLACK);
        } else
            say_at(8 + dx, 102, &FONT_B, ui.note, C_BLACK);
        return;
    }
    box(0, 98, 240, 24, c);
    say_at(8, 102, &FONT_B, ui.hold && ui.chord ? "PLAY A NEW CHORD" : ui.hold ? "KEYS PLAY LEAD" : "KEYS PLAY PAD", C_BLACK);
    if (ui.frozen)
        say_right(232, 102, &FONT_B, "FROZEN", C_BLACK);
    else if (ui.one)
        say_right(232, 102, &FONT_B, "1-KEY", C_BLACK);
    else if (ui.hold)
        say_right(232, 102, &FONT_B, "HOLD", C_BLACK);
}

/* a name and its value; returns where the next can start */
static int32_t pair(int32_t x, int32_t y, const char *name, const char *v, uint16_t c)
{
    x = say_at(x, y + 1, &FONT_XS, name, C_GRAY) + 5;
    return say_at(x, y, &FONT_B, v, c);
}

static void paint_sign(void)
{
    char t[32];
    float v[4];
    uint32_t k;
    say_at(8, 4, &FONT_B, ui.sound < 0 ? "v1" : ui.sound < 4 ? ST_MEET[ui.sound] : "C^OTE-VERTU", C_WHITE);
    if (ui.sound >= 0) say_right(232, 5, &FONT_XS, "v1", C_GRAY);
    bullet(22, 41, 15, "2", M_ORANGE);
    say_at(46, 25, &FONT_L, ENGINE_NAME[ui.pad], C_WHITE);
    bullet(22, 77, 15, "1", M_GREEN);
    say_at(46, 61, &FONT_L, topo_lead_shape_name((uint32_t)ui.lead), C_WHITE);
    sign_band();
    say_at(pair(8, 127, "REVERB", ui.on ? MODEL[ui.model] : "OFF", M_ORANGE), 127, &FONT_B, "", C_WHITE);
    put_n(t, ui.echo); pair(112, 127, "ECHO", t, M_ORANGE);
    put_n(t, ui.octave); pair(178, 127, "OCT", t, M_ORANGE);
    put_n(t, ui.tape); pair(8, 145, "TAPE", t, M_ORANGE);
    put_n(t, ui.dust); pair(80, 145, "DUST", t, M_ORANGE);
    page_values(0, v);
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t x = 8 + (int32_t)i * 58;
        say_at(x, 165, &FONT_XS, LINE[0].knob[i], C_GRAY);
        put_n(t, ui.knob[i]);
        say_at(x, 179, &FONT_M, t, M_ORANGE);
        rail((float)x + 2.0f, 208.0f, (float)x + 46.0f, 208.0f, 2.0f, M_TRACK);
        rail((float)x + 2.0f, 208.0f, (float)x + 2.0f + 0.44f * (float)ui.knob[i], 208.0f, 2.0f, M_ORANGE);
    }
    k = put_s(t, ui.loop == TOPO_LOOP_EMPTY ? "NONE" : ui.loop == TOPO_LOOP_PLAY ? "RUNNING " : ui.loop == TOPO_LOOP_STOPPED ? "STOPPED " : "REC");
    if (ui.used && (ui.loop == TOPO_LOOP_PLAY || ui.loop == TOPO_LOOP_STOPPED)) put_n(t + k, ui.used);
    pair(8, 219, "LOOPS", t, C_WHITE);
    k = 0;
    if (ui.half) k = put_s(t, "HALF ");
    if (ui.rev) k += put_s(t + k, "REVERSE");
    if (k) say_right(232, 220, &FONT_XS, t, C_WHITE);
}

static void paint_line(void)
{
    static const char *const EX[5][3] = {{0, 0, 0}, {"LEAD", "TAPE", "DUST"}, {"VIBRATO", "LOOP LEVEL", "LOOP WEAR"}, {0, 0, 0}, {0, 0, 0}};
    const metro_line_t *m = &LINE[ui.page];
    char t[24];
    float v[4];
    int32_t x = 8;
    page_values(ui.page, v);
    if (m->no[0]) { bullet(18, 15, 11, m->no, m->c); x = 36; }
    say_at(x, 3, &FONT_M, m->title, C_WHITE);
    say_right(232, 8, &FONT_XS, m->to, m->c);
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t y = 32 + (int32_t)i * 41;
        float x1 = 12.0f + 2.16f * (float)ui.knob[i], ry = (float)y + 25.0f;
        int32_t e = say_at(8, y, &FONT_B, m->knob[i], C_WHITE);
        if (ui.page == 2u && i == 2u) {              /* the echo's time in seconds */
            int32_t d = (int32_t)(topo_engine_echo_secs(&engine) * 10.0f + 0.5f);
            uint32_t k = put_n(t, d / 10); t[k++] = '.'; k += put_n(t + k, d % 10); put_s(t + k, " s");
        } else
            put_n(t, ui.knob[i]);
        say_right(232, y, &FONT_B, t, m->c);
        say_at(e + 8, y + 1, &FONT_XS, line_station(m, v[i]), C_GRAY);
        rail(12.0f, ry, 228.0f, ry, 3.0f, M_TRACK);
        rail(12.0f, ry, x1, ry, 3.0f, m->c);
        for (uint32_t j = 0; j < m->n; j++) {        /* its stations */
            float sx = 12.0f + 216.0f * (float)j / (float)(m->n - 1u);
            box((int32_t)sx, y + 24, 2, 3, sx <= x1 ? C_BLACK : C_GRAY);
        }
        disc(x1, ry, 7.0f, C_WHITE);
        disc(x1, ry, 4.0f, C_BLACK);
    }
    for (uint32_t i = 0; i < 3u && EX[ui.page][0]; i++) {
        x = 8 + (int32_t)i * 78;
        say_at(x, 199, &FONT_XS, EX[ui.page][i], C_GRAY);
        if (ui.page == 1u && i == 0u) put_s(t, topo_lead_shape_name((uint32_t)ui.lead));
        else put_n(t, ui.extra[i]);
        say_at(x, 211, &FONT_B, t, m->c);
    }
    if (ui.page == 1u) {                              /* the audio load, and the blocks that came late since power-on */
        uint32_t k = put_s(t, "CPU "); k += put_n(t + k, ui.cpu); k += put_s(t + k, "  LATE "); put_n(t + k, ui.late);
        say_right(232, 226, &FONT_XS, t, C_GRAY);
    }
}

/* the loops' rings: rounded rectangles side by side at the left and the foot, as lines share a tunnel */
#define RING_R 22.0f
static const float RING[TOPO_LOOPS][4] = {{18, 34, 222, 202}, {32, 66, 180, 188}, {46, 98, 138, 174}};   /* x0 y0 x1 y1 */

static void ring_draw(const float q[4], uint16_t c)
{
    const float R = RING_R, w = 4.0f;      /* rings and boxes both 9 wide */
    int32_t x0 = (int32_t)q[0], y0 = (int32_t)q[1], x1 = (int32_t)q[2], y1 = (int32_t)q[3], r = (int32_t)R;
    box(x0 + r, y0 - 4, x1 - x0 - 2 * r, 9, c);
    box(x0 + r, y1 - 4, x1 - x0 - 2 * r, 9, c);
    box(x0 - 4, y0 + r, 9, y1 - y0 - 2 * r, c);
    box(x1 - 4, y0 + r, 9, y1 - y0 - 2 * r, c);
    ring_in(q[0] + R, q[1] + R, R - w - 0.5f, R + w + 0.5f, x0 - 5, y0 - 5, x0 + r - 1, y0 + r - 1, c);
    ring_in(q[2] - R, q[1] + R, R - w - 0.5f, R + w + 0.5f, x1 - r, y0 - 5, x1 + 5, y0 + r - 1, c);
    ring_in(q[0] + R, q[3] - R, R - w - 0.5f, R + w + 0.5f, x0 - 5, y1 - r, x0 + r - 1, y1 + 5, c);
    ring_in(q[2] - R, q[3] - R, R - w - 0.5f, R + w + 0.5f, x1 - r, y1 - r, x1 + 5, y1 + 5, c);
}

/* the place u (0..1) of the way round from the shared station at the foot, going left, up, right and back */
#define RING_X 84.0f
static void ring_at(const float q[4], float u, float *x, float *y)
{
    const float R = RING_R, a = 1.5708f * R, w = q[2] - q[0] - 2.0f * R, h = q[3] - q[1] - 2.0f * R;
    const float s0 = RING_X - q[0] - R, len = 2.0f * (w + h) + 4.0f * a;
    const float part[9] = {s0, a, h, a, w, a, h, a, w - s0};
    const float cx[2] = {q[0] + R, q[2] - R}, cy[2] = {q[1] + R, q[3] - R};
    float s = u * len;
    uint32_t i = 0;
    while (i < 8u && s > part[i]) s -= part[i++];
    float g = s / a * 0.25f, sn = topo_fsin(g), cs = topo_fsin(g + 0.25f);
    switch (i) {
    case 0: *x = RING_X - s; *y = q[3]; break;
    case 1: *x = cx[0] - R * sn; *y = cy[1] + R * cs; break;
    case 2: *x = q[0]; *y = cy[1] - s; break;
    case 3: *x = cx[0] - R * cs; *y = cy[0] - R * sn; break;
    case 4: *x = cx[0] + s; *y = q[1]; break;
    case 5: *x = cx[1] + R * sn; *y = cy[0] - R * cs; break;
    case 6: *x = q[2]; *y = cy[0] + s; break;
    case 7: *x = cx[1] + R * cs; *y = cy[1] + R * sn; break;
    default: *x = cx[1] - s; *y = q[3]; break;
    }
}

static void paint_loops(void)
{
    char t[24];
    uint32_t k = 0, order[TOPO_LOOPS] = {0, 1, 2}, n = (uint32_t)ui.used;
    for (uint32_t i = 1; i < n; i++)                  /* the longest loop has the longest line */
        for (uint32_t j = i; j > 0u && engine.loop.layer[order[j]].len > engine.loop.layer[order[j - 1u]].len; j--) {
            uint32_t s = order[j]; order[j] = order[j - 1u]; order[j - 1u] = s;
        }
    say_at(8, 4, &FONT_B, ui.loop == TOPO_LOOP_REC ? "RECORDING" : ui.loop != TOPO_LOOP_ARMED ? "LOOPS"
                              : ui.hold ? "NEXT STOP: YOUR FIRST NOTE" : "TURN HOLD ON TO RECORD", ui.loop == TOPO_LOOP_REC ? M_YELLOW : C_WHITE);
    if (ui.loop == TOPO_LOOP_REC) { k = put_n(t, ui.secs); put_s(t + k, " s"); say_right(232, 4, &FONT_B, t, M_YELLOW); }
    else if (ui.loop == TOPO_LOOP_PLAY) {
        t[0] = 0;
        if (ui.half) k = put_s(t, "HALF ");
        if (ui.rev) put_s(t + k, "REVERSE");
        say_right(232, 4, &FONT_B, t, C_WHITE);
    }
    if (engine.loop.take && n < TOPO_LOOPS)           /* the line being built */
        ring_draw(RING[n], ui.loop == TOPO_LOOP_REC ? M_YELLOW : M_TRACK);
    for (uint32_t i = 0; i < n; i++) {
        const topo_loop_layer_t *y = &engine.loop.layer[order[i]];
        const uint16_t c = LOOP_C[order[i]];
        const float *q = RING[i], inv = 1.0f / (float)(y->len ? y->len : 1u);
        float px, py;
        ring_draw(q, c);
        for (uint32_t j = 0, stops = 0; j < y->n && stops < 48u; j++)
            if (y->ev[j].on) {
                ring_at(q, (float)y->ev[j].t * inv, &px, &py);
                disc(px, py, 2.0f, C_BLACK);
                stops++;
            }
        k = put_n(t, (int32_t)((y->len + 50u) / 1000u)); t[k++] = '.'; k += put_n(t + k, (int32_t)((y->len + 50u) / 100u % 10u)); put_s(t + k, "s");
        say_right((int32_t)q[2] - 9, (int32_t)q[1] + 12, &FONT_XS, t, c);
    }
    if (n || engine.loop.take)                        /* the station they share: every loop starts here */
        for (uint32_t s = 0; s < 2u; s++)
            rail(RING_X, RING[n + (engine.loop.take && n < TOPO_LOOPS ? 1u : 0u) - 1u][3], RING_X, 202.0f, s ? 4.0f : 7.0f, s ? C_BLACK : C_WHITE);
    for (uint32_t i = 0; i < n; i++) {                /* the trains, over everything */
        const float *q = RING[i], len = (float)engine.loop.layer[order[i]].len;
        float u = (float)ui.train[order[i]] / 400.0f, ax, ay, bx, by;
        ring_at(q, u, &ax, &ay);
        u += 260.0f / (len > 260.0f * 8.0f ? 260.0f * 40.0f : 260.0f * 28.0f);
        ring_at(q, u >= 1.0f ? u - 1.0f : u, &bx, &by);
        rail(ax, ay, bx, by, 4.0f, C_WHITE);
    }
    say_at(8, 220, &FONT_B, ENGINE_NAME[ui.pad], M_ORANGE);
    say_right(232, 220, &FONT_B, topo_lead_shape_name((uint32_t)ui.lead), M_GREEN);
    if (ui.frozen) say_at(120 - say_w(&FONT_XS, "FROZEN") / 2, 221, &FONT_XS, "FROZEN", C_WHITE);
}

static void paint_map(void)
{
    static const char *const STOP[4] = {"REVERB", "ECHO", "TAPE", "DUST"};
    char t[12];
    rail(24, 52, 76, 52, 4, M_ORANGE); rail(76, 52, 114, 90, 4, M_ORANGE); rail(114, 90, 114, 208, 4, M_ORANGE);
    rail(216, 52, 164, 52, 4, M_GREEN); rail(164, 52, 126, 90, 4, M_GREEN); rail(126, 90, 126, 208, 4, M_GREEN);
    disc(24, 52, 9, C_WHITE); disc(24, 52, 5, C_BLACK);
    disc(216, 52, 9, C_WHITE); disc(216, 52, 5, C_BLACK);
    say_at(8, 18, &FONT_B, ENGINE_NAME[ui.pad], M_ORANGE);
    say_right(232, 18, &FONT_B, topo_lead_shape_name((uint32_t)ui.lead), M_GREEN);
    for (uint32_t i = 0; i < 4u; i++) {
        float y = 106.0f + 28.0f * (float)i;
        rail(114, y, 126, y, 7, C_WHITE); rail(114, y, 126, y, 4, C_BLACK);
        say_at(142, (int32_t)y - 8, &FONT_B, STOP[i], C_WHITE);
        if (i == 0u) put_s(t, ui.on ? MODEL[ui.model] : "OFF");
        else put_n(t, i == 1u ? ui.echo : i == 2u ? ui.tape : ui.dust);
        say_right(98, (int32_t)y - 8, &FONT_B, t, M_ORANGE);
    }
    box(96, 208, 48, 20, C_WHITE);
    say_at(120 - say_w(&FONT_B, "OUT") / 2, 210, &FONT_B, "OUT", C_BLACK);
    say_at(8, 220, &FONT_XS, "v1", C_GRAY);
}

/* gather what is shown, and paint at most one band: half a screen at a time, so the keys are never left waiting long */
static void ui_run(uint32_t touched)
{
    static uint32_t last, started, note_from;
    static const char *note_was;
    const uint32_t now = plat_ms();
    float v[4];
    ui_t *u = &ui;
    if (!started) started = now | 1u;
    if (touched) ui_touch = now;
    if (now - last < 50u)
        return;
    last = now;
    if (!ui_todo) {
        const char *note = note_text && (int32_t)(note_until - now) > 0 ? note_text : 0;
        { uint8_t *z = (uint8_t *)u; for (uint32_t i = 0; i < sizeof *u; i++) z[i] = 0; }
        if (note != note_was) { note_was = note; note_from = now; }
        u->loop = (int32_t)topo_loop_state(&engine.loop);
        u->page = page;
        u->used = engine.loop.used;
        u->view = page ? UI_LINE : now - started < 2200u && !ui_touch ? UI_MAP
                : (engine.loop.run || engine.loop.take) && !note && (!ui_touch || now - ui_touch > 2500u || engine.loop.take) ? UI_LOOPS : UI_SIGN;
        page_values(page, v);
        for (uint32_t i = 0; i < 4u; i++) u->knob[i] = (int32_t)(v[i] * 100.0f + 0.5f);
        u->extra[0] = (int32_t)(engine.lead.vib * 100.0f + 0.5f);
        u->extra[1] = (int32_t)((page == 2u ? engine.loop.level : engine.tape.amount_t) * 100.0f + 0.5f);
        u->extra[2] = (int32_t)((page == 2u ? engine.loop.wear : engine.tape.dust_t) * 100.0f + 0.5f);
        u->pad = (int32_t)engine.drone.engine; u->lead = engine.lead.shape;
        u->model = (int32_t)(ctl.model % TOPO_REVERB_COUNT); u->on = engine.reverb_on;
        u->echo = (int32_t)(ctl.feedback * 100.0f + 0.5f);
        u->tape = (int32_t)(engine.tape.amount_t * 100.0f + 0.5f); u->dust = (int32_t)(engine.tape.dust_t * 100.0f + 0.5f);
        u->octave = topo_fm1_octave; u->hold = engine.keys.hold_latched; u->chord = (int32_t)chord_page;
        u->frozen = frozen(); u->one = engine.keys.one_finger; u->sound = sound_at;
        u->half = engine.loop.half; u->rev = engine.loop.reverse;
        u->note = note;
        if (note) u->slide = now - note_from < 250u ? 5 - (int32_t)(now - note_from) / 50 : 0;
        if (u->view == UI_LOOPS) {
            u->secs = (int32_t)(engine.loop.take_ms / 1000u);
            for (uint32_t i = 0; i < engine.loop.used && i < TOPO_LOOPS; i++)
                u->train[i] = (int32_t)(400.0f * engine.loop.layer[i].pos / (float)engine.loop.layer[i].len) % 400;
        }
        if (page == 1u) { u->cpu = (int32_t)plat_cpu_pct(); u->late = (int32_t)plat_xruns(); }
#if PROBE
        u->at_map = probe_btn * 16 + probe_enc;
#endif
        const uint8_t *a = (const uint8_t *)&ui, *b = (const uint8_t *)&ui_was;
        for (uint32_t i = 0; i < sizeof ui; i++)
            if (a[i] != b[i]) { ui_todo = 3u; break; }
        if (!ui_todo)
            return;
        ui_was = ui;
    }
    const uint32_t b = ui_todo & 1u ? 0u : 1u;
    band_y = b ? 144 : 0;
    cv_begin(240, b ? 96u : 144u, C_BLACK);
    if (ui.view == UI_MAP) paint_map();
    else if (ui.view == UI_LINE) paint_line();
    else if (ui.view == UI_LOOPS) paint_loops();
    else paint_sign();
#if PROBE
    {
        char t[24];
        uint32_t k = put_s(t, "BTN "); k += put_n(t + k, probe_btn); k += put_s(t + k, " ENC "); put_n(t + k, probe_enc);
        box(0, 0, 240, 20, C_BLACK);
        say_at(8, 2, &FONT_B, t, C_WHITE);
    }
#endif
    cv_blit(0, (uint32_t)band_y);
    ui_todo &= ~(1u << b);
}
