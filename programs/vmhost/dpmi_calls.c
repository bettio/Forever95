/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 31h, the DPMI host's own calls (ADR-337). A call that is refused sets
 * the carry and leaves AX the function's number, as Windows 95's do: it gives
 * none of DPMI 1.0's error codes (D3SEL, D3INFO).
 */
#include "dpmi_state.h"

#define DIGITS 4U
#define DESCRIPTORS 0x00U

cpu_next_t dpmi_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t function = regs->eax & DPMI_WORD;
    bool did = false;

    if ((function >> 8) == DESCRIPTORS) {
        did = dpmi_segments_call(dpmi, vm, regs);
    } else {
        dos_say(dpmi->dos, dpmi->said, ((function >> 4) & 0xF0U) | (function & 0x0FU), "INT31.",
                function, DIGITS);
    }
    if (did) {
        regs->eflags &= ~(uint32_t) CPU_FLAG_CARRY;
    } else {
        regs->eflags |= CPU_FLAG_CARRY;
    }

    return CpuGoOn;
}
