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

#include "dos_calls.h"

#define DIGITS 4U
#define LAST_REAL_CALL 0x0302U
#define LAST_WATCH_CALL 0x0B03U
/*
 * What 0400h says of the host, as Windows 95's (D3INFO): 0.90, for an 80386
 * and with virtual memory, an 80486, and the interrupts the two controllers
 * give, from 08h and from 70h.
 */
#define HOST_VERSION 0x005AU
#define HOST_FLAGS 0x000DU
#define HOST_PROCESSOR 4U
#define HOST_CONTROLLERS 0x0870U
/* 0E00h's: an 80387 is there. Below that, the two bits that 0E01h sets. */
#define COPROCESSOR 0x0034U
#define COPROCESSOR_ENABLED 1U
#define COPROCESSOR_EMULATED 2U

static void version(GuestRegs *regs)
{
    dos_set_word(&regs->eax, HOST_VERSION);
    dos_set_word(&regs->ebx, HOST_FLAGS);
    regs->ecx = (regs->ecx & ~0xFFU) | HOST_PROCESSOR;
    dos_set_word(&regs->edx, HOST_CONTROLLERS);
}

/*
 * The one pair of DPMI 1.0's calls Windows 95 answers. A client that wants its
 * coprocessor instructions to fault, to do them by itself, is refused: that
 * is not built. PROVISIONAL: 0E01h was asked with BX 0 alone.
 */
static bool coprocessor_call(Dpmi *dpmi, GuestRegs *regs, bool *built_out)
{
    switch (regs->eax & 0xFFU) {
    case 0x00:
        dos_set_word(&regs->eax, COPROCESSOR | dpmi->client->coprocessor);
        return true;
    case 0x01:
        *built_out = (regs->ebx & COPROCESSOR_EMULATED) == 0;
        if (*built_out) {
            dpmi->client->coprocessor = (uint8_t) (regs->ebx & COPROCESSOR_ENABLED);
        }
        return *built_out;
    default:
        return false;
    }
}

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
    case 0x04:
        did = function == 0x0400U;
        if (did) {
            version(regs);
        }
        break;
    case 0x09:
        did = dpmi_flag_call(regs);
        break;
    /* Watched addresses, of which Windows 95 has four. */
    case 0x0B:
        built = function > LAST_WATCH_CALL;
        break;
    case 0x0E:
        did = coprocessor_call(dpmi, regs, &built);
        break;
    /* Windows 95 refuses every other too, 0A00h's vendors and the rest of DPMI 1.0 (D3INFO). */
    default:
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
