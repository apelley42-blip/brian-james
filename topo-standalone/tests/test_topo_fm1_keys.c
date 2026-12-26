/* Host tests for the FM-1 keys: the pad with HOLD off, the lead over a kept chord with HOLD on, and swapping chords. */
#include <assert.h>
#include <stdio.h>
#include "topo_fm1_keys.h"
#include "topo_fm1_controls.h"

#define ARP (1u << TOPO_FM1_HOLD_BUTTON_BIT)
#define K(n) (1u << (n))
static topo_keys_t k;
static void scan(uint32_t notes, uint32_t buttons) { topo_fm1_sync_keys(&k, notes, buttons); }
static int has(int key) { for (int i = 0; i < k.count; i++) if (k.held[i] == TOPO_FM1_FIRST_KEY_MIDI + key) return 1; return 0; }
#define LEAD(key) (k.lead_gate && k.lead_note == TOPO_FM1_FIRST_KEY_MIDI + (key))

int main(void) {
    topo_keys_init(&k);
    topo_fm1_octave = 0;
    /* HOLD off: the pad only */
    scan(K(0) | K(4), 0);
    assert(k.count == 2 && !k.lead_gate);
    topo_fm1_octave = 1; scan(K(0) | K(4), 0);
    assert(k.count == 2 && has(12) && has(16));
    topo_fm1_octave = 0; scan(K(4), 0);
    assert(k.count == 1 && has(4));

    /* ARP keeps the chord; its own keys do not play the lead, even while still down */
    scan(K(0) | K(4) | K(7), ARP);                      /* two of them land in the same scan as ARP */
    scan(K(0) | K(4) | K(7), 0);
    assert(k.hold_latched && k.count == 3 && !k.lead_gate);
    scan(K(7), 0); scan(0, 0);
    assert(k.count == 3 && !k.lead_gate);

    /* the lead falls back to the key still down, most recent first */
    scan(K(12), 0); assert(LEAD(12));
    scan(K(12) | K(14), 0); assert(LEAD(14));
    scan(K(12) | K(14) | K(16), 0); assert(LEAD(16));
    scan(K(12) | K(16), 0); assert(LEAD(16));
    scan(K(12), 0); assert(LEAD(12));
    topo_fm1_octave = 1; scan(K(12), 0); assert(LEAD(12));      /* an octave change moves the next note, not this one */
    scan(0, 0); assert(!k.lead_gate);
    topo_fm1_octave = 0;
    assert(k.count == 3 && has(0) && has(4) && has(7));

    /* keys with ARP down are a new chord; the old one goes at the first of them; HOLD stays on */
    scan(0, ARP); assert(k.count == 3 && k.hold_latched);
    scan(K(2), ARP); assert(k.count == 1 && has(2) && !k.lead_gate);
    scan(K(5) | K(9), ARP); assert(k.count == 3 && has(2) && has(5) && has(9));
    scan(K(5) | K(9), 0); assert(k.hold_latched && !k.lead_gate);
    scan(0, 0); assert(k.count == 3);
    scan(K(9), 0); assert(LEAD(9) && k.count == 3);
    scan(0, 0);

    /* a tap turns it off and the chord goes */
    scan(0, ARP); scan(0, 0);
    assert(!k.hold_latched && k.count == 0);
    /* a tap with nothing down: the lead alone */
    scan(0, ARP); scan(0, 0); scan(K(3), 0);
    assert(k.hold_latched && k.count == 0 && LEAD(3));
    scan(K(3), ARP); assert(LEAD(3));
    scan(K(3), 0); assert(!k.hold_latched && !k.lead_gate && has(3));   /* off: the key still down becomes the pad's */
    scan(0, 0); assert(k.count == 0);

    /* one-finger chords: the chord held as it goes on is the shape, and it sounds on */
    scan(K(0) | K(4) | K(11), 0);
    topo_fm1_one_finger(&k);
    assert(k.one_finger && k.shape_n == 2 && k.shape[0] == 4 && k.shape[1] == 11);
    scan(K(0) | K(4) | K(11), 0); assert(k.count == 3 && has(0) && has(4) && has(11));
    scan(0, 0); assert(k.count == 0);
    scan(K(5), 0); assert(k.count == 3 && has(5) && has(9) && has(16));
    scan(K(5) | K(7), 0); assert(k.count == 3 && has(7) && has(11) && has(18));      /* the last key pressed */
    scan(K(5), 0); assert(has(5) && has(9) && has(16));                              /* and back */
    scan(K(5), ARP); scan(0, 0); assert(k.hold_latched && k.count == 3 && has(5));   /* HOLD keeps it, */
    scan(K(12), 0); assert(LEAD(12) && k.count == 3); scan(0, 0);                    /* the lead plays single notes, */
    scan(0, ARP); scan(K(2), ARP); scan(K(2), 0); scan(0, 0);
    assert(k.hold_latched && k.count == 3 && has(2) && has(6) && has(13));           /* ARP and one key changes chord */
    scan(0, ARP); scan(0, 0); assert(!k.hold_latched && k.count == 0);
    topo_fm1_one_finger(&k); scan(K(3), 0); assert(!k.one_finger && k.count == 1 && has(3));
    scan(0, 0);
    printf("test_topo_fm1_keys: PASS\n");
    return 0;
}
