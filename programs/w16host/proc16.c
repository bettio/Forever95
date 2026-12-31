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
 * What is sent to a window goes to the task's WH_CALLWNDPROC hook first, when
 * there is one (hook16.c): the thunk is where it passes.
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define PROC_ARGUMENT_BYTES 10U
#define WORD_MASK 0xFFFFUL

#define WM_QUERYENDSESSION 0x0011U
#define WM_ENDSESSION 0x0016U
#define WM_ENTERMENULOOP 0x0211U
#define WM_EXITMENULOOP 0x0212U

/* The thunk of @p far16 as a procedure of @p kind, made once; 0 when there is no room. */
static uint32_t thunk_of(W16Host *host, uint32_t far16, w16_proc_t kind)
{
    uint32_t free_slot = W16_PROCS32;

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

static bool is_thunk_entry(const W16Host *host, uint32_t far16)
{
    return (far16 >> 16) == host->thunk_entries.selector && host->thunk_entries.stride != 0;
}

uint32_t w16_proc32(W16Host *host, uint32_t far16, w16_proc_t kind)
{
    if (far16 == 0) {
        return 0;
    }
    if (is_thunk_entry(host, far16)) {
        uint32_t index =
            ((far16 & WORD_MASK) - host->thunk_entries.first_offset) / host->thunk_entries.stride;

        return index < W16_PROCS16 ? host->procs16[index] : 0;
    }

    return thunk_of(host, far16, kind);
}

uint32_t w16_proc_shown(W16Host *host, uint32_t proc32)
{
    uint32_t slot;
    uint32_t far16 =
        host->os->proc32_slot(host->os_context, proc32, &slot) ? 0 : w16_proc16(host, proc32);
    uint32_t shown = far16 != 0 ? thunk_of(host, far16, W16ProcShown) : 0;

    return shown != 0 ? shown : proc32;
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

static uint32_t call_proc32(W16Host *host, uint32_t proc32, const W16Message *message)
{
    return host->os->call_proc(host->os_context, proc32, message->hwnd, message->message,
                               message->wparam, message->lparam);
}

/* What a message gets that no 16-bit code is shown: its 32-bit procedure's answer, or USER32's own.
 */
static uint32_t answer_unshown(W16Host *host, const W16Proc32 *proc, const W16Message *message)
{
    if (proc != NULL && proc->kind == W16ProcDialog) {
        return 0;
    }
    if (proc != NULL && proc->kind == W16ProcShown) {
        return call_proc32(host, w16_proc32(host, proc->far16, W16ProcWindow), message);
    }

    return host->os->default_proc(host->os_context, message->hwnd, message->message,
                                  message->wparam, message->lparam);
}

/* A message that a hook was shown as @p told, for a 32-bit procedure: as it was, unless the hook
 * changed it. */
static uint32_t pass_on(W16Host *host, uint32_t proc32, const W16Message *message32,
                        const W16Converted *shown, const W16Message *told)
{
    W16Converted changed;
    uint32_t answer;

    if (w16_message_same(told, &shown->message) ||
        w16_message_for(host, proc32, told, &changed) != W16MessageConverted) {
        return call_proc32(host, proc32, message32);
    }
    answer = call_proc32(host, proc32, &changed.message);

    return w16_answer_to32(host, message32, w16_answer_to16(host, told, answer, &changed), shown);
}

/* Whether @p message is what a loop is dispatching, which it is once. */
static bool is_dispatched(W16Host *host, const W16Message *message)
{
    bool dispatched = host->dispatching && w16_message_same(message, &host->loop_message);

    if (dispatched) {
        host->dispatching = false;
    }

    return dispatched;
}

/* A menu opens and closes, which EndMenu has to know (menu16.c). */
static void note_menu(W16Host *host, uint32_t message)
{
    if (message == WM_ENTERMENULOOP) {
        host->menus_open++;
    } else if (message == WM_EXITMENULOOP && host->menus_open != 0) {
        host->menus_open--;
    }
}

uint32_t w16_proc_call(W16Host *host, uint32_t slot, uint32_t hwnd, uint32_t message,
                       uint32_t wparam, uint32_t lparam)
{
    const W16Proc32 *proc = slot < W16_PROCS32 ? &host->procs32[slot] : NULL;
    uint16_t dgroup = (uint16_t) (host->task.hinstance + 1U);
    const W16Message message32 = {hwnd, message, wparam, lparam};
    bool dispatched = is_dispatched(host, &message32);
    W16Converted converted;
    W16Message told;
    uint32_t far16;
    GuestRegs regs = {0};

    note_menu(host, message);
    if (host->leaving && (message == WM_QUERYENDSESSION || message == WM_ENDSESSION)) {
        return 1;
    }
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
        return answer_unshown(host, proc, &message32);
    }
    told = converted.message;
    far16 = proc->far16;
    if (host->show_sent != NULL && !dispatched &&
        (proc->kind == W16ProcWindow || proc->kind == W16ProcShown)) {
        far16 = w16_proc16(host, host->show_sent(host, &regs, hwnd,
                                                 host->os->proc32(host->os_context, slot), &told));
    }
    if (far16 == 0) {
        return 0;
    }
    if (is_thunk_entry(host, far16)) {
        return pass_on(host, w16_proc32(host, far16, W16ProcWindow), &message32, &converted, &told);
    }
    if (converted.sent != NULL) {
        converted.sent->taken = true;
    }

    const uint16_t words[5] = {
        (uint16_t) told.hwnd,           (uint16_t) told.message, (uint16_t) told.wparam,
        (uint16_t) (told.lparam >> 16), (uint16_t) told.lparam,
    };

    if (w16_call_far(host, &regs, (uint16_t) (far16 >> 16), (uint16_t) far16, words, 5) !=
        CpuRunReturned) {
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
    if (index == W16_ENTRY_FAULT_BACK) {
        return w16_fault_back(host, regs);
    }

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
