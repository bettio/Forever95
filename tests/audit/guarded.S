/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A function the i386 audit lets use CPUID and CR4, as cpu_vme.S's are
 * (ADR-400): both go through, and anything else a later CPU has is still
 * refused there. Never linked into anything.
 */
.code32
.text
.globl cpu_vme_sample
cpu_vme_sample:
    cpuid
    movl %cr4, %eax
    movl %eax, %cr4
    bswap %eax
