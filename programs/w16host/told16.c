/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's InterruptRegister, a program told of its own faults. Its routine
 * is entered on its own stack, from the place of the fault. It goes back there
 * by IRET, leaves by Throw, or returns to say that the fault is not its own,
 * and then it is answered as any other (run.w16_faultcall).
 */

#include "w16_handlers.h"

#include "dos_calls.h"

bool w16_task_is_own(const W16Host *host, uint16_t task)
{
    return task == 0 || task == host->task.htask;
}

/* InterruptRegister(hTask, lpfnIntCallback): once a task. */
cpu_next_t th16_InterruptRegister(W16Host *host, GuestRegs *regs)
{
    uint32_t routine = w16_arg32(host, regs, 0);
    bool taken =
        w16_task_is_own(host, w16_arg16(host, regs, 4)) && routine != 0 && host->fault_routine == 0;

    if (taken) {
        host->fault_routine = routine;
    }
    w16_set_ax(regs, taken ? 1U : 0U);

    return CpuGoOn;
}

/* InterruptUnRegister(hTask). */
cpu_next_t th16_InterruptUnRegister(W16Host *host, GuestRegs *regs)
{
    bool there = w16_task_is_own(host, w16_arg16(host, regs, 0)) && host->fault_routine != 0;

    if (there) {
        host->fault_routine = 0;
    }
    w16_set_ax(regs, there ? 1U : 0U);

    return CpuGoOn;
}

/*
 * The routine finds its return address first, then AX, the fault's number and
 * a word of TOOLHELP's own, and an interrupt's IP, CS and FLAGS.
 */
bool w16_fault_told(W16Host *host, GuestRegs *regs, uint16_t number)
{
    GuestRegs told = *regs;
    uint32_t routine = host->fault_routine;
    uint16_t back = (uint16_t) (host->thunk_entries.first_offset +
                                W16_ENTRY_FAULT_BACK * host->thunk_entries.stride);
    const uint16_t words[] = {
        (uint16_t) regs->eflags,
        regs->cs,
        (uint16_t) regs->eip,
        0,
        number,
        (uint16_t) regs->eax,
        host->thunk_entries.selector,
        back,
    };

    if (routine == 0 || host->thunk_entries.selector == 0) {
        return false;
    }
    for (uint32_t at = 0; at < sizeof(words) / sizeof(words[0]); at++) {
        if (!cpu_push16(host->vm, &told, words[at])) {
            return false;
        }
    }
    told.cs = (uint16_t) (routine >> 16);
    told.eip = routine & DOS_OFFSET_MASK;
    *regs = told;

    return true;
}

/* The routine has returned: the fault as it was, to be answered as one that nobody takes. */
cpu_next_t w16_fault_back(W16Host *host, GuestRegs *regs)
{
    uint16_t words[6];

    for (uint32_t at = 0; at < sizeof(words) / sizeof(words[0]); at++) {
        if (!cpu_pop16(host->vm, regs, &words[at])) {
            return w16_end(host, W16_EXIT_FATAL);
        }
    }
    dos_set_word(&regs->eax, words[0]);
    regs->eip = words[3];
    regs->cs = words[4];
    dos_set_word(&regs->eflags, words[5]);

    return host->os->fault_answer(host->os_context, words[1], regs);
}
