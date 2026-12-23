/* Start-up for the standalone firmware: a port of Topo's fm1_cstart (firmware/src/main.c).
 * Kept: the boot guard and its entry to UBOOT recovery, the NOINIT survival rules, the clear and copy
 * of .bss, .pool, .data and .ram_text, the stack/write/bus/PC guards, and the reset-source bookkeeping.
 * Dropped: the second core (fm1_cpu1_stop), which the standalone does not use.
 * Derived from Topo, GPL-3.0-only. */
#include <stdint.h>
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_time.h"

#define BOOTGUARD_MAGIC 0x42475244u

/* survives resets (NOINIT in app.ld); a failed boot counts here and enters UBOOT on the second try */
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));

extern uint32_t _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[];
extern uint32_t _data_load[], _data_start[], _data_end[];
extern uint32_t _rt_load[], _rt_start[], _rt_end[];

extern int main(void);

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 2u) {          /* two failed boots in a row: the loader takes over */
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;                           /* code that must run from RAM */
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    main();
    for (;;)
        ;
}

/* Crash handler the BSP calls after it records the fault: reset the core so the boot guard can count it */
static void fm1_fault(const fm1_crash_t *c)
{
    (void)c;
    fm1_core_reset();
}
