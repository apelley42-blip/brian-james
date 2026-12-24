#include "topo_echo.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static topo_echo_t e;

int main(void) {
    const float hg[4] = {1.0f, 1.0f, 0.0f, 0.0f};   /* head 1 both sides, head 2 silent */

    /* 1. Silence in, silence out. */
    topo_echo_init(&e);
    topo_echo_set_length_secs(&e, 0.5f);
    topo_echo_set_feedback(&e, 0.5f);
    float el, er, xl, xr;
    for (int i = 0; i < 20000; ++i) {
        topo_echo_tick(&e, 0.0f, hg, 0.0f, 0.0f, &el, &er, &xl, &xr);
        assert(el == 0.0f && er == 0.0f && xl == 0.0f && xr == 0.0f);
    }

    /* 2. An impulse comes back as a tape repeat at about the set length (0.5 s = 22050 samples at 44.1 kHz),
     *    and the repeats decay with feedback below 1. */
    topo_echo_init(&e);
    topo_echo_set_length_secs(&e, 0.5f);
    topo_echo_set_feedback(&e, 0.5f);
    double before = 0.0, around = 0.0, later = 0.0;
    for (int i = 0; i < 200000; ++i) {                 /* about 4.5 s */
        topo_echo_tick(&e, i == 0 ? 0.5f : 0.0f, hg, 0.0f, 0.0f, &el, &er, &xl, &xr);
        assert(fabsf(el) < 10.0f && fabsf(er) < 10.0f);
        if (i < 15000) before += fabs(el);
        if (i >= 20000 && i < 26000) around += fabs(el);
        if (i >= 150000) later += fabs(el);
    }
    assert(before == 0.0);                             /* nothing before the first repeat */
    assert(around > 0.0);                              /* the repeat lands near 0.5 s */
    assert(later < around);                            /* and decays */

    /* 3. The tape is 13781 samples (1.25 s at 11.025 kHz; shortened to fit the FM-1 RAM). */
    printf("tape: %u samples int16 (%u bytes), echoplex: %u bytes\n",
           (unsigned)TOPO_TAPE_N, (unsigned)(TOPO_TAPE_N * 2), (unsigned)(TOPO_PLEX_N * 2));
    assert(TOPO_TAPE_N == 13781);

    printf("test_topo_echo: PASS\n");
    return 0;
}
