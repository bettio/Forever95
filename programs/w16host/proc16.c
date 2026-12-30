/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Procedures across widths (w16_proc.h). A 16-bit procedure called through
 * its 32-bit thunk runs on the task's stack below the innermost entry's
 * caller, with AX and DS the task's DGROUP: an EXE's exported procedures
 * take DS from AX (the loader made their "push ds; pop ax" NOPs) and a
 * library's load their own. It can only be called while the task is
 * inside an entry, as it always is when USER32 calls a procedure: its
 * GetMessage, DispatchMessage, SendMessage, CreateWindow. A thunk called
 * with no entry in progress answers as no procedure would (PROVISIONAL).
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define PROC_ARGUMENT_BYTES 10U
#define WORD_MASK 0xFFFFUL

uint32_t w16_proc32(W16Host *host, uint32_t far16, w16_proc_t kind)
{
    uint32_t free_slot = W16_PROCS32;

    if (far16 == 0) {
        return 0;
    }
    if ((far16 >> 16) == host->thunk_entries.selector && host->thunk_entries.stride != 0) {
        uint32_t index =
            ((far16 & WORD_MASK) - host->thunk_entries.first_offset) / host->thunk_entries.stride;

        return index < W16_PROCS16 ? host->procs16[index] : 0;
    }
    for (uint32_t slot = 0; slot < W16_PROCS32; slot++) {
        if (host->procs32[slot].far16 == far16 && host->procs32[slot].kind == kind) {
            return host->os->proc32(host->os_context, slot);
        }
        if (host->procs32[slot].far16 == 0 && free_slot == W16_PROCS32) {
            free_slot = slot;
        }
    }
    if (free_slot == W16_PROCS32) {
        return 0;
    }
    host->procs32[free_slot].far16 = far16;
    host->procs32[free_slot].kind = (uint8_t) kind;

    return host->os->proc32(host->os_context, free_slot);
}

uint32_t w16_proc16(W16Host *host, uint32_t proc32)
{
    uint32_t slot = 0;
    uint32_t free_index = W16_PROCS16;

    if (proc32 == 0) {
        return 0;
    }
    if (host->os->proc32_slot(host->os_context, proc32, &slot) && slot < W16_PROCS32) {
        return host->procs32[slot].far16;
    }
    for (uint32_t index = 0; index < W16_PROCS16; index++) {
        if (host->procs16[index] == proc32) {
            free_index = index;
            break;
        }
        if (host->procs16[index] == 0 && free_index == W16_PROCS16) {
            free_index = index;
        }
    }
    if (free_index == W16_PROCS16 || host->thunk_entries.selector == 0) {
        return 0;
    }
    host->procs16[free_index] = proc32;

    return (uint32_t) host->thunk_entries.selector << 16 |
           (host->thunk_entries.first_offset + free_index * host->thunk_entries.stride);
}

uint32_t w16_proc_call(W16Host *host, uint32_t slot, uint32_t hwnd, uint32_t message,
                       uint32_t wparam, uint32_t lparam)
{
    const W16Proc32 *proc = slot < W16_PROCS32 ? &host->procs32[slot] : NULL;
    uint16_t dgroup = (uint16_t) (host->task.hinstance + 1U);
    const W16Message message32 = {hwnd, message, wparam, lparam};
    W16Converted converted;
    GuestRegs regs = {0};

    regs.ss = host->vm->stack_ss;
    regs.esp = host->vm->stack_esp;
    regs.eax = dgroup;
    regs.ds = dgroup;
    /*
     * A message Win16 lacks, or one that cannot be converted, never reaches 16-bit code; nor
     * does any while a fault's box is up, its stack under the fault (ADR-295, PROVISIONAL), or
     * while a Throw is on its way out.
     */
    if (proc == NULL || proc->far16 == 0 || host->live_entries == 0 || host->boxing ||
        host->thrown.on ||
        w16_message_to16(host, &message32, &converted, &regs) != W16MessageConverted) {
        return proc != NULL && proc->kind == W16ProcDialog
                   ? 0
                   : host->os->default_proc(host->os_context, hwnd, message, wparam, lparam);
    }

    const W16Message *message16 = &converted.message;
    const uint16_t words[5] = {
        (uint16_t) message16->hwnd,   (uint16_t) message16->message,
        (uint16_t) message16->wparam, (uint16_t) (message16->lparam >> 16),
        (uint16_t) message16->lparam,
    };

    if (w16_call_far(host, &regs, (uint16_t) (proc->far16 >> 16), (uint16_t) proc->far16, words,
                     5) != CpuRunReturned) {
        return 0;
    }

    uint32_t answer = w16_answer_to32(
        host, &message32, (regs.eax & WORD_MASK) | (regs.edx & WORD_MASK) << 16, &converted);

    return proc->kind == W16ProcDialog ? regs.eax & WORD_MASK : answer;
}

W16Callback w16_callback(W16Host *host, const GuestRegs *regs, uint32_t proc, uint32_t data)
{
    W16Callback callback = {host, *regs, proc, data};
    uint16_t dgroup = (uint16_t) (host->task.hinstance + 1U);

    callback.regs.eax = dgroup;
    callback.regs.ds = dgroup;
    callback.regs.es = 0;

    return callback;
}

uint32_t w16_call_back(const W16Callback *callback, const uint16_t *words, uint32_t count)
{
    GuestRegs regs = callback->regs;

    if (callback->proc == 0 ||
        w16_call_far(callback->host, &regs, (uint16_t) (callback->proc >> 16),
                     (uint16_t) callback->proc, words, count) != CpuRunReturned) {
        return 0;
    }

    return (regs.eax & WORD_MASK) | (regs.edx & WORD_MASK) << 16;
}

/* An entry of the THUNK block: a 32-bit procedure called as a Pascal (hWnd, msg, wParam, lParam).
 */
cpu_next_t w16_thunk_entry(W16Host *host, uint16_t index, GuestRegs *regs)
{
    uint32_t proc32 = index < W16_PROCS16 ? host->procs16[index] : 0;
    const W16Message message16 = {w16_arg16(host, regs, 8), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)};
    W16Converted converted;
    uint32_t result = 0;

    /* A message 16-bit code sends that cannot be converted ends its task, naming it. */
    if (w16_message_for(host, proc32, &message16, &converted) != W16MessageConverted) {
        char name[W16_MESSAGE_NAME_SIZE];

        w16_message_name(message16.message, name, sizeof(name));
        host->os->stub(host->os_context, name);
        return w16_end(host, W16_EXIT_UNBUILT);
    }
    if (proc32 != 0) {
        const W16Message *message32 = &converted.message;

        result = w16_answer_to16(host, &message16,
                                 host->os->call_proc(host->os_context, proc32, message32->hwnd,
                                                     message32->message, message32->wparam,
                                                     message32->lparam),
                                 &converted);
    }
    w16_set_dx_ax(regs, result);

    return cpu_far_return(host->vm, regs, PROC_ARGUMENT_BYTES) ? CpuGoOn : CpuStop;
}
