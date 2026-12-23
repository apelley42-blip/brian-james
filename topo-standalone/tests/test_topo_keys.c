#include "topo_keys.h"
#include "topo_standalone_core.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    topo_keys_t k;
    topo_keys_init(&k);
    assert(!topo_keys_any_held(&k));
    assert(topo_keys_press(&k, 67));
    assert(topo_keys_press(&k, 53));
    assert(!topo_keys_press(&k, 53));          /* already held */
    assert(topo_keys_press(&k, 64));
    assert(topo_keys_press(&k, 60));
    assert(topo_keys_press(&k, 57));
    assert(!topo_keys_press(&k, 72));          /* chord full at five notes */
    uint8_t chord[TOPO_KEYS_MAX_CHORD];
    uint8_t n = topo_keys_chord(&k, chord);
    assert(n == 5 && chord[0] == 53 && chord[1] == 57 && chord[2] == 60 && chord[3] == 64 && chord[4] == 67);
    topo_keys_release(&k, 60);
    n = topo_keys_chord(&k, chord);
    assert(n == 4 && chord[0] == 53 && chord[1] == 57 && chord[2] == 64 && chord[3] == 67);
    topo_keys_release(&k, 99);                 /* not held: no effect */
    assert(k.count == 4);
    assert(topo_keys_any_held(&k));
    topo_keys_set_hold(&k, true);
    assert(k.hold_latched);

    /* the drone follows the chord: the first sync starts the notes */
    topo_drone_t d;
    topo_drone_init(&d, 44100.0f, 72.0f);
    topo_keys_t c;
    topo_keys_init(&c);
    topo_keys_press(&c, 53); topo_keys_press(&c, 57); topo_keys_press(&c, 60); topo_keys_press(&c, 64); topo_keys_press(&c, 67);
    topo_keys_sync_drone(&c, &d);
    for (int i = 0; i < 5; ++i) assert(d.v[i].on);
    assert(!d.v[5].on);
    assert(d.v[0].freq > 170.0f && d.v[0].freq < 175.0f);   /* F3 */
    /* releasing E4 stops that slot's note and the slots after it move up */
    topo_keys_release(&c, 64);
    topo_keys_sync_drone(&c, &d);
    assert(d.v[0].on && d.v[1].on && d.v[2].on && d.v[3].on && !d.v[4].on);
    assert(d.v[3].freq > 390.0f && d.v[3].freq < 400.0f);   /* G4 now in slot 3 */
    /* nothing changed: no retrigger, the voices keep sounding */
    topo_keys_sync_drone(&c, &d);
    assert(d.v[0].on && d.v[1].on && d.v[2].on && d.v[3].on);
    /* all keys up: the drone stops */
    topo_keys_release(&c, 53); topo_keys_release(&c, 57); topo_keys_release(&c, 60); topo_keys_release(&c, 67);
    topo_keys_sync_drone(&c, &d);
    for (int i = 0; i < 8; ++i) assert(!d.v[i].on);

    /* the garden starts only after the hold: a key down with KEY HOLD for TOPO_GARDEN_START_MS */
    topo_scheduler_t s;
    topo_scheduler_init(&s);
    topo_scheduler_set_key_state(&s, true, true, 0u);
    topo_event_t ev[TOPO_MAX_EVENTS];
    topo_scheduler_tick(&s, TOPO_GARDEN_START_MS - 1u, ev, TOPO_MAX_EVENTS);
    assert(!s.garden_active);
    topo_scheduler_tick(&s, TOPO_GARDEN_START_MS, ev, TOPO_MAX_EVENTS);
    assert(s.garden_active);

    /* letting go before the hold ends cancels it */
    topo_scheduler_t s2;
    topo_scheduler_init(&s2);
    topo_scheduler_set_key_state(&s2, true, true, 0u);
    topo_scheduler_set_key_state(&s2, false, false, 5000u);
    topo_scheduler_tick(&s2, TOPO_GARDEN_START_MS + 10u, ev, TOPO_MAX_EVENTS);
    assert(!s2.garden_active);

    printf("test_topo_keys: PASS\n");
    return 0;
}
