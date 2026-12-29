/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Says in a box whether the processor that runs it has CPUID, by the flag that
 * a program can change only where it is there. PCs have had it since the
 * Pentium; the engine's processor is a 486 without it (ADR-950), so this tells
 * which of the two is at work, as CPU.COM does for DOS programs. It ends with 1
 * where CPUID is there, else with 0.
 */
#include "kit.h"

const char w16_name[] = "CPU16";

/* The flags with the ID flag, bit 21, the other way: whether it stayed so. */
WORD cpu_has_id(void);
#pragma aux cpu_has_id = \
    ".386" \
    "pushfd" \
    "pop eax" \
    "mov ebx, eax" \
    "xor eax, 200000h" \
    "push eax" \
    "popfd" \
    "pushfd" \
    "pop eax" \
    "push ebx" \
    "popfd" \
    "xor eax, ebx" \
    "shr eax, 21" \
    "and ax, 1" \
    value[ax] modify[bx];

int w16_main(void)
{
    WORD there = cpu_has_id();

    w16_line("cpuid");
    w16_dec("there", there);
    w16_flush();
    MessageBox(NULL,
               there ? "This processor has CPUID." : "This processor has no CPUID, as a 486.",
               w16_name, MB_OK);
    return there;
}
