/* SPDX-License-Identifier: GPL-3.0-only */
#include "topo_engine.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    /* Dm7 held: D3 F3 A3 C4 = 50 53 57 60 */
    const uint8_t dm7[4] = {50, 53, 57, 60};

    /* 1. A chord tone stays put. */
    assert(topo_garden_follow_chord(57, dm7, 4) == 57);   /* A3 */
    assert(topo_garden_follow_chord(62, dm7, 4) == 62);   /* D4 */

    /* 2. A non-chord tone moves to the nearest held pitch class, octave kept. */
    assert(topo_garden_follow_chord(64, dm7, 4) == 65);   /* E4 -> F4 (one semitone up) */
    assert(topo_garden_follow_chord(67, dm7, 4) == 65);   /* G4 -> F4 (two semitones down) */
    assert(topo_garden_follow_chord(59, dm7, 4) == 60);   /* B3 -> C4 */
    assert(topo_garden_follow_chord(69, dm7, 4) == 69);   /* A4 is a chord tone */

    /* 3. Every result is a held pitch class and within six semitones. */
    for (int m = 36; m <= 96; ++m) {
        int r = topo_garden_follow_chord(m, dm7, 4);
        int d = r - m;
        assert(d >= -6 && d <= 6);
        int pc = ((r % 12) + 12) % 12, ok = 0;
        for (int i = 0; i < 4; ++i)
            if (dm7[i] % 12 == pc)
                ok = 1;
        assert(ok);
    }

    /* 4. A single held note takes the whole garden to its pitch class. */
    const uint8_t c[1] = {60};
    assert(topo_garden_follow_chord(64, c, 1) == 60);     /* E4 -> C4 */
    assert(topo_garden_follow_chord(55, c, 1) == 60);     /* G3 -> C4 (5 up, nearer than 7 down) */

    printf("test_topo_garden_chord: all checks passed\n");
    return 0;
}
