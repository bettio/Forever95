/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Instructions an 80386 does not have, one of each kind the audit looks for,
 * so that the audit can be seen to refuse them. ud2 is here because it is the
 * one later encoding the audit allows, and it must not be what fails this.
 * Never linked into anything.
 */
.code32
.text
.globl audit_forbidden
audit_forbidden:
    ud2
    bswap %eax
    cmpxchg %ecx, (%edx)
    cmovz %eax, %ebx
    cpuid
    movl %cr4, %eax
    movaps %xmm0, %xmm1
