/* Host tests for the melody voice (topo_lead.c): it sounds only while a key is down, and at the played pitch. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "topo_lead.h"

static float peak(topo_lead_t *l, int n) {
    float m = 0.0f;
    for (int i = 0; i < n; i++) {
        float x = fabsf(topo_lead_sample(l));
        if (x > m) m = x;
    }
    return m;
}

int main(void) {
    topo_lead_t l;
    topo_lead_init(&l, 44100.0f);
    assert(peak(&l, 1000) == 0.0f);                 /* silent until a key is down */

    topo_lead_note_on(&l, 69);                      /* A4 = 440 Hz */
    assert(fabsf(l.freq - 440.0f) < 0.01f);
    assert(peak(&l, 4410) > 0.3f);                  /* sounds after the attack */

    topo_lead_note_on(&l, 81);                      /* A5 = 880 Hz */
    assert(fabsf(l.target - 880.0f) < 0.05f);

    topo_lead_note_off(&l);
    peak(&l, 44100);                                /* a second of release: gone */
    assert(peak(&l, 1000) < 1e-4f);

    /* every sound speaks while a key is down, and the shape wraps around */
    for (uint32_t sh = 0; sh < TOPO_LEAD_COUNT; sh++) {
        topo_lead_init(&l, 44100.0f);
        topo_lead_set_shape(&l, sh);
        assert(l.shape == sh);
        topo_lead_note_on(&l, 60);
        assert(peak(&l, 4410) > 0.05f);
        topo_lead_note_off(&l);
        peak(&l, 6 * 44100);                       /* a let-go pluck rings on */
        assert(peak(&l, 1000) < 1e-4f);
    }
    /* a held pluck dies away; a held sine beats, which it only does if its two sines are really apart */
    topo_lead_init(&l, 44100.0f);
    topo_lead_set_shape(&l, TOPO_LEAD_PLUCK);
    topo_lead_note_on(&l, 69);
    { float first = peak(&l, 4410); peak(&l, 88200); assert(peak(&l, 4410) < 0.05f * first); }
    topo_lead_init(&l, 44100.0f);
    topo_lead_note_on(&l, 69);
    { float lo = 1.0f, hi = 0.0f; peak(&l, 4410);
      for (int i = 0; i < 100; i++) { float m = peak(&l, 441); if (m < lo) lo = m; if (m > hi) hi = m; }
      assert(lo < 0.3f * hi); }
    /* vibrato: none at the start of a note, there once it is held, none with the amount at 0 */
    for (int amount = 0; amount < 2; amount++) {
        topo_lead_init(&l, 44100.0f);
        l.vib = (float)amount;
        topo_lead_note_on(&l, 69);
        float p = l.phase, early = 0.0f, late = 0.0f;
        for (int i = 0; i < 66150; i++) {
            topo_lead_sample(&l);
            float inc = l.phase - p; if (inc < 0.0f) inc += 1.0f;
            p = l.phase;
            float off = fabsf(inc * 44100.0f / 440.0f - 1.0f);
            if (i > 0 && i < 13000 && off > early) early = off;
            if (i > 44100 && off > late) late = off;
        }
        assert(early < 0.001f);
        assert(amount ? late > 0.025f && late < 0.032f : late < 0.001f);
    }
    topo_lead_set_shape(&l, TOPO_LEAD_COUNT);
    assert(l.shape == TOPO_LEAD_SINE);

    printf("test_topo_lead: PASS\n");
    return 0;
}
