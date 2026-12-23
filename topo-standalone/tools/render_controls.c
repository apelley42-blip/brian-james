/* Renders 12 s through the standalone engine with the flat control map applied: a held F major 9 chord,
 * KNOB 1 and KNOB 3 turned, ALGORITHM up, PLAY start at 4 s, FX off at 8 s. Writes 16-bit stereo WAV.
 * Host build only: gcc -std=c11 -O2 ... tools/render_controls.c (see the Makefile of this repo). */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include "topo_engine.h"
#include "topo_fm1_controls.h"
#include "topo_keys.h"

static uint32_t rng(void) { static uint32_t s = 7; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

int main(void) {
    enum { SR = 44100, SECS = 12, BLOCK = 256 };
    static topo_engine_t e;
    static topo_fm1_controls_t c;
    static int32_t lr[2 * BLOCK];
    int32_t enc[TOPO_FM1_ENC_COUNT] = {0};
    topo_engine_init(&e, rng);
    topo_fm1_controls_init(&c);
    topo_fm1_octave = 0;
    int notes[5] = {53, 57, 60, 64, 67};
    for (int i = 0; i < 5; i++) topo_keys_press(&e.keys, (uint8_t)notes[i]);
    topo_keys_set_hold(&e.keys, true);
    FILE *f = fopen("/tmp/brian-james-controls.wav", "wb");
    uint32_t frames = SR * SECS, data = frames * 4;
    fwrite("RIFF", 4, 1, f); put32(f, 36 + data); fwrite("WAVEfmt ", 8, 1, f); put32(f, 16);
    put16(f, 1); put16(f, 2); put32(f, SR); put32(f, SR * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 4, 1, f); put32(f, data);
    double sumsq = 0; int32_t peak = 0; uint32_t done = 0; int started = 0, bypassed = 0;
    while (done < frames) {
        uint32_t t = done / SR;
        uint32_t buttons = 0;
        for (int i = 0; i < TOPO_FM1_ENC_COUNT; i++) enc[i] = 0;
        if (done == 0) { enc[TOPO_FM1_ENC_K1] = 16; enc[TOPO_FM1_ENC_K3] = -12; enc[TOPO_FM1_ENC_ALGO] = 5; }
        if (t >= 4 && !started) { buttons = 1u << TOPO_FM1_BTN_PLAY; started = 1; }
        if (t >= 8 && !bypassed) { buttons = 1u << TOPO_FM1_BTN_FX; bypassed = 1; }
        topo_fm1_controls_update(&e, &c, enc, buttons);
        topo_engine_render_i24(&e, lr, BLOCK);
        for (int i = 0; i < 2 * BLOCK; i++) {
            int32_t s = lr[i] >> 8;
            int16_t out = (int16_t)(s > 32767 ? 32767 : (s < -32768 ? -32768 : s));
            fwrite(&out, 2, 1, f);
            int32_t a = abs(out); if (a > peak) peak = a;
            sumsq += (double)out * out;
        }
        done += BLOCK;
    }
    fclose(f);
    printf("wrote /tmp/brian-james-controls.wav: peak %d of 32767, RMS %.0f\n", peak, sqrt(sumsq / (2.0 * done)));
    return 0;
}
