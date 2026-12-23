/* SPDX-License-Identifier: GPL-3.0-only
 * Renders the garden (GLITCH and STRINGS parts) through the voices, ROOM, the plate and the echo into a stereo WAV
 * (44.1 kHz, 16-bit). Usage: render_garden out.wav [seconds]. Host only: it proves the chain makes sound. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "topo_engine.h"


static uint32_t rng_state = 0x9E3779B9u;
static uint32_t rng_next(void) {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5;
    return rng_state;
}

static topo_engine_t engine;

static void write_u32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc((v >> 24) & 255, f); }
static void write_u16(FILE *f, uint16_t v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }

static int16_t clip16(float x) {
    x = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
    return (int16_t)(x * 32000.0f);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: render_garden out.wav [seconds]\n"); return 1; }
    float seconds = argc > 2 ? (float)atof(argv[2]) : 30.0f;
    uint32_t total = (uint32_t)(seconds * TOPO_ENGINE_SR);

    topo_engine_init(&engine, rng_next);
    /* the drone chord is the held keys: F3 A3 C4 E4 G4 (F major 9), and KEY HOLD starts the garden at 20 s */
    topo_keys_press(&engine.keys, 53);
    topo_keys_press(&engine.keys, 57);
    topo_keys_press(&engine.keys, 60);
    topo_keys_press(&engine.keys, 64);
    topo_keys_press(&engine.keys, 67);
    topo_keys_set_hold(&engine.keys, true);

    FILE *f = fopen(argv[1], "wb");
    if (!f) { perror("fopen"); return 1; }
    uint32_t data_bytes = total * 4u;
    fwrite("RIFF", 1, 4, f); write_u32(f, 36u + data_bytes); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); write_u32(f, 16u); write_u16(f, 1u); write_u16(f, 2u);
    write_u32(f, 44100u); write_u32(f, 44100u * 4u); write_u16(f, 4u); write_u16(f, 16u);
    fwrite("data", 1, 4, f); write_u32(f, data_bytes);

    float block[2 * 256];
    uint32_t written = 0;
    while (written < total) {
        uint32_t n = total - written > 256u ? 256u : total - written;
        topo_engine_render(&engine, block, n);
        for (uint32_t i = 0; i < n; ++i) {
            int16_t l = clip16(block[2 * i]), r = clip16(block[2 * i + 1]);
            fputc(l & 255, f); fputc((l >> 8) & 255, f);
            fputc(r & 255, f); fputc((r >> 8) & 255, f);
        }
        written += n;
    }
    fclose(f);
    printf("rendered %.1f s to %s, voices in use at end: %zu, dropped %u\n",
           seconds, argv[1], topo_voice_driver_active(&engine.drv), (unsigned)engine.drv.dropped);
    return 0;
}
