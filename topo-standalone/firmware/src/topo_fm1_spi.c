/* SPDX-License-Identifier: GPL-3.0-only
 * SPI1 interrupt for the standalone: the standalone does not use SPI, so the handler does nothing.
 * It exists because the BSP's fm1_isr.S vector names it. */
void fm1_spi1_irq(void) { }
