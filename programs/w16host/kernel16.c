/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* KERNEL's entries: a task's start, and DOS through DOS3Call (W1 §1). */

#include "w16_handlers.h"

#define RETURN_ADDRESS 4U

uint16_t w16_arg16(W16Host *host, const GuestRegs *regs, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_read16(host->vm, regs->ss, ((regs->esp & 0xFFFFU) + RETURN_ADDRESS + at) & 0xFFFFU,
                      &value);

    return value;
}

uint32_t w16_arg32(W16Host *host, const GuestRegs *regs, uint32_t at)
{
    return (uint32_t) w16_arg16(host, regs, at) | ((uint32_t) w16_arg16(host, regs, at + 2U) << 16);
}

void w16_set_ax(GuestRegs *regs, uint16_t value)
{
    regs->eax = (regs->eax & 0xFFFF0000UL) | value;
}

void w16_set_dx_ax(GuestRegs *regs, uint32_t value)
{
    w16_set_ax(regs, (uint16_t) (value & 0xFFFFU));
    regs->edx = (regs->edx & 0xFFFF0000UL) | (value >> 16);
}

/* InitTask: register-based; AX 0 tells the startup it failed. */
cpu_next_t k16_InitTask(W16Host *host, GuestRegs *regs)
{
    if (!w16_init_task(host->vm, &host->task, regs)) {
        w16_set_ax(regs, 0);
    }

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}

/* WaitEvent(hTask): one task to a process, so nothing ever waits (PROVISIONAL). */
cpu_next_t k16_WaitEvent(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_wait_event(&host->task));

    return CpuGoOn;
}

/*
 * DOS3Call: INT 21h's registers in, its answers out, the flags included, as a
 * raw INT 21h's (W1: the two answer alike).
 */
cpu_next_t k16_DOS3Call(W16Host *host, GuestRegs *regs)
{
    if (dos_int21(host->vm, regs) != CpuGoOn) {
        return CpuStop;
    }

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}
