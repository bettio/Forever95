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
#define LAST_REAL_CALL 0x0302U

cpu_next_t dpmi_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t function = regs->eax & DPMI_WORD;
    bool built = true;
    bool did = false;

    switch (function >> 8) {
    case 0x00:
        did = dpmi_segments_call(dpmi, vm, regs);
        break;
    case 0x01:
    case 0x05:
    case 0x06:
    case 0x07:
    case 0x08:
        did = dpmi_memory_call(dpmi, vm, regs);
        break;
    case 0x02:
        did = dpmi_vectors_call(dpmi, vm, regs);
        break;
    case 0x03:
        if (function > LAST_REAL_CALL) {
            did = dpmi_real_address(dpmi, vm, regs);
        } else if (dpmi_real_call(dpmi, vm, regs)) {
            /* The registers are real mode's from here on, and its return ends the call. */
            return CpuGoOn;
        }
        break;
    case 0x09:
        did = dpmi_flag_call(regs);
        break;
    default:
        built = false;
        break;
    }
    if (!built) {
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
