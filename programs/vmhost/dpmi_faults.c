/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client's processor exceptions (ADR-341), as Windows 95 gave them to
 * D3EXC. A handler set by 0203h has the fault in a frame on the host's stack
 * and goes on, by a far return, wherever that frame then says. With none set,
 * an exception real mode knows too is an interrupt's, the client's own or
 * real mode's, and any other ends the program.
 */
#include "dpmi_state.h"

/*
 * Real mode knows 0 to 5 and 7, by the DPMI specification. D3EXC saw 0, 3, 4
 * and 5 come so, and 1 and 3 do no harm with nothing set; 2 and 7 are
 * PROVISIONAL.
 */
#define KNOWN_TO_REAL_MODE 0x000000BFU

static cpu_next_t not_handled(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs)
{
    return ((KNOWN_TO_REAL_MODE >> vector) & 1U) != 0 ? dpmi_software(dpmi, vm, vector, regs)
                                                      : dpmi_ends_by(dpmi, vector);
}

cpu_next_t dpmi_raise(Dpmi *dpmi, Vm *vm, uint8_t vector, uint32_t error, GuestRegs *regs)
{
    DpmiAddress handler = dpmi->client->faults[vector];

    if (handler.selector == dpmi->client->rom_selector &&
        handler.offset == DPMI_AT_FAULTS + vector) {
        return not_handled(dpmi, vm, vector, regs);
    }

    return dpmi_enter_exception(dpmi, vm, regs, handler, error) ? CpuGoOn
                                                                : dpmi_ends_by(dpmi, vector);
}

/*
 * A client's handler goes on to the one before it by a jump, its frame still
 * on the stack. So the code at fault is gone back to first, where that frame
 * says, and has there what it would have had with no handler set.
 */
bool dpmi_fault_stub(Dpmi *dpmi, Vm *vm, uint32_t at, GuestRegs *regs, cpu_next_t *next_out)
{
    if (at < DPMI_AT_FAULTS || at >= DPMI_AT_FAULTS + DPMI_EXCEPTIONS) {
        return false;
    }
    *next_out = cpu_far_return(vm, regs, 0) ? dpmi_level_return(dpmi, vm, regs) : dpmi_lost(dpmi);
    if (*next_out == CpuGoOn) {
        *next_out = not_handled(dpmi, vm, (uint8_t) (at - DPMI_AT_FAULTS), regs);
    }

    return true;
}

bool dpmi_fault(Dpmi *dpmi, Vm *vm, const CpuEvent *event, GuestRegs *regs, cpu_next_t *next_out)
{
    if (vm->mode != CpuModeProtected) {
        return false;
    }
    /* The processor has no more of them than the client can have handlers for. */
    *next_out = dpmi_raise(dpmi, vm, (uint8_t) event->vector, event->error, regs);

    return true;
}
