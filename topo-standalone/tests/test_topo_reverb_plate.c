#include "topo_reverb_plate.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static topo_reverb_plate_t p;

int main(void) {
    /* 1. Silence in, silence out. */
    topo_reverb_plate_init(&p);
    topo_reverb_plate_set_decay(&p, 0.7f);
    float ol, or_;
    for (int i = 0; i < 20000; ++i) {
        topo_reverb_plate_tick(&p, 0.0f, &ol, &or_);
        assert(ol == 0.0f && or_ == 0.0f);
    }

    /* 2. An impulse rings after the predelay, stays bounded, and decays. */
    topo_reverb_plate_init(&p);
    topo_reverb_plate_set_decay(&p, 0.7f);
    double early = 0.0, late = 0.0;
    for (int i = 0; i < 88200; ++i) {                 /* 2 s */
        float in = (i == 0) ? 0.5f : 0.0f;
        topo_reverb_plate_tick(&p, in, &ol, &or_);
        assert(fabsf(ol) < 10.0f && fabsf(or_) < 10.0f);
        if (i >= 1500 && i < 20000) early += fabs(ol) + fabs(or_);
        if (i >= 70000) late += fabs(ol) + fabs(or_);
    }
    assert(early > 0.0);                              /* the plate rings */
    assert(late < early);                             /* and decays */

    printf("plate buffer: %u floats (%u bytes)\n", (unsigned)TOPO_PLATE_BUFFER_FLOATS,
           (unsigned)(TOPO_PLATE_BUFFER_FLOATS * sizeof(float)));
    printf("test_topo_reverb_plate: PASS\n");
    return 0;
}
