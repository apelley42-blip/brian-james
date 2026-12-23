/* TIMER5 interrupt for the standalone firmware: a reduced port of Topo's fm1_timer5_irq.
 * Kept: the acknowledge, the key/button scan tick (fm1_input_tick) and a millisecond counter.
 * Dropped: the USB, UART MIDI and TRS paths, which the standalone does not use.
 * Derived from Topo, GPL-3.0-only. */
#include <stdint.h>
#include "fm1_timer.h"
#include "fm1_time.h"
#include "fm1_input.h"

volatile uint32_t topo_fm1_ms;   /* milliseconds since boot, from the 24 MHz TIMER4 */

void fm1_timer5_irq(void)
{
    static uint32_t last, acc;
    uint32_t t0 = fm1_ticks();
    fm1_timer5_ack();
    fm1_input_tick();
    acc += t0 - last;
    last = t0;
    while (acc >= 1000u * FM1_TICKS_PER_US) {
        acc -= 1000u * FM1_TICKS_PER_US;
        topo_fm1_ms++;
    }
}
