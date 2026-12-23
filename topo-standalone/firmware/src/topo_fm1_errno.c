/* SPDX-License-Identifier: GPL-3.0-only
 * errno for the math library linked into the FM-1 build (it reports domain errors through __errno).
 * Only this one symbol is needed from the C library, so the link does not take the whole of libc. */
static int errno_value;
int *__errno(void) { return &errno_value; }
