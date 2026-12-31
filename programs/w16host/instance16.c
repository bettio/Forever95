/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MakeProcInstance and FreeProcInstance. A program's exported procedures
 * expect their data segment in AX on entry: the loader made their
 * prologs' "push ds; pop ax" NOPs, so whoever calls them sets AX. An
 * instance of a procedure is a thunk that does, "mov ax, DGROUP; jmp far
 * procedure", eight bytes in a code block of the task's. A library's
 * procedures load their own data segment, so a library's instance answers
 * the procedure itself. A freed thunk is made again for the next instance
 * (the block's size and reuse are PROVISIONAL). GetCodeHandle, which looks
 * through a thunk, is here too.
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define THUNK_SIZE 8U
#define MOV_AX 0xB8U
#define JMP_FAR 0xEAU

/* MakeProcInstance(lpProc, hInstance): the thunk's far address, or the procedure, or 0. */
cpu_next_t k16_MakeProcInstance(W16Host *host, GuestRegs *regs)
{
    uint16_t instance = w16_arg16(host, regs, 0);
    uint32_t procedure = w16_arg32(host, regs, 2);

    w16_set_dx_ax(regs, 0);
    if (procedure == 0) {
        return CpuGoOn;
    }
    if (w16_library_of(host, instance) >= 0) {
        w16_set_dx_ax(regs, procedure);
        return CpuGoOn;
    }
    if (host->thunk_block == 0) {
        host->thunk_block = w16_global_alloc_code(host->global, W16_THUNKS * THUNK_SIZE);
    }
    if (host->thunk_block == 0) {
        return CpuGoOn;
    }
    for (uint32_t slot = 0; slot < W16_THUNKS; slot++) {
        if ((host->thunks_used[slot / 32U] & (1UL << (slot % 32U))) != 0) {
            continue;
        }

        uint16_t dgroup = (uint16_t) ((instance != 0 ? instance : host->task.hinstance) + 1U);
        uint16_t offset = (uint16_t) (slot * THUNK_SIZE);
        uint8_t code[THUNK_SIZE] = {
            MOV_AX,
            (uint8_t) dgroup,
            (uint8_t) (dgroup >> 8),
            JMP_FAR,
            (uint8_t) procedure,
            (uint8_t) (procedure >> 8),
            (uint8_t) (procedure >> 16),
            (uint8_t) (procedure >> 24),
        };
        uint16_t selector = w16_global_selector(host->thunk_block);

        if (!cpu_write(host->vm, selector, offset, code, sizeof(code))) {
            return CpuGoOn;
        }
        host->thunks_used[slot / 32U] |= 1UL << (slot % 32U);
        w16_set_dx_ax(regs, (uint32_t) selector << 16 | offset);
        return CpuGoOn;
    }

    return CpuGoOn;
}

/* FreeProcInstance(lpProc): a thunk MakeProcInstance made, given back. */
cpu_next_t k16_FreeProcInstance(W16Host *host, GuestRegs *regs)
{
    uint32_t thunk = w16_arg32(host, regs, 0);
    uint32_t slot = (thunk & DOS_OFFSET_MASK) / THUNK_SIZE;

    if (host->thunk_block != 0 && (thunk >> 16) == w16_global_selector(host->thunk_block) &&
        (thunk & DOS_OFFSET_MASK) % THUNK_SIZE == 0 && slot < W16_THUNKS) {
        host->thunks_used[slot / 32U] &= ~(1UL << (slot % 32U));
    }

    return CpuGoOn;
}

/* GetCodeHandle(lpProc): the block of the segment that a procedure is in, its selector in DX; that
 * of the procedure itself for an instance of it. */
cpu_next_t k16_GetCodeHandle(W16Host *host, GuestRegs *regs)
{
    uint32_t procedure = w16_arg32(host, regs, 0);
    uint8_t code[THUNK_SIZE];

    if (host->thunk_block != 0 && (procedure >> 16) == w16_global_selector(host->thunk_block) &&
        cpu_read(host->vm, (uint16_t) (procedure >> 16), procedure & DOS_OFFSET_MASK, code,
                 sizeof(code))) {
        procedure = (uint32_t) (code[6] | (uint32_t) code[7] << 8) << 16;
    }
    w16_set_dx_ax(regs, w16_global_handle(host->global, (uint16_t) (procedure >> 16)));

    return CpuGoOn;
}
