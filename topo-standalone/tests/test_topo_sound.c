/* Host tests for whole sounds: what is kept comes back the same, and nonsense from the store is harmless. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "topo_sound.h"

static topo_engine_t e;
static topo_fm1_controls_t c;

int main(void) {
    topo_sound_t s;
    topo_engine_init(&e, 0);
    topo_fm1_controls_init(&c);
    topo_sound_get(&s, &e, &c);
    assert(!memcmp(&s, &TOPO_SOUND_START, sizeof s));            /* the start sound is what the engine starts as */
    for (unsigned i = 0; i < TOPO_SOUND_SLOTS; i++) {
        topo_sound_set(&TOPO_SOUND_FACTORY[i], &e, &c);
        topo_sound_get(&s, &e, &c);
        assert(!memcmp(&s, &TOPO_SOUND_FACTORY[i], sizeof s));
    }
    memset(&s, 0xFF, sizeof s);                                  /* every float a NaN */
    topo_sound_set(&s, &e, &c);
    topo_keys_press(&e.keys, 60);
    static float b[2 * 441];
    for (int i = 0; i < 200; i++) {
        topo_engine_render(&e, b, 441);
        for (int j = 0; j < 882; j++) assert(fabsf(b[j]) <= 1.0f);
    }
    printf("test_topo_sound: PASS\n");
    return 0;
}
