/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_hook.h"
#include "gui_keyboard.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * Hooks. The message filters are built: WH_MSGFILTER on one thread's chain
 * or every thread's, and WH_SYSMSGFILTER on every thread's, which
 * CallMsgFilterA calls and the window system's own modal loops will. WH_CBT
 * and WH_GETMESSAGE are built on a thread of the caller's own process: MFC
 * sets the first on each of its threads (ADR-248), a music player's library
 * the second on its main one. Any other type Windows 95 has, and one of
 * those two on another process's thread or on every thread, ends the program
 * that asks for it (ADR-026): a program that sets a hook counts on it being
 * called, and one never called would fail it later and somewhere else. Each
 * type is built, measured first, with the program that needs it.
 */

/* The types Windows 95 numbers, from WH_MSGFILTER to WH_CALLWNDPROCRET. */
#define WH_FIRST (-1)
#define WH_LAST 12

/* The code WH_GETMESSAGE's hooks are always called with. */
#define HC_ACTION 0U

#define ERROR_INVALID_HOOK_HANDLE 1404U
#define ERROR_INVALID_HOOK_FILTER 1426U
#define ERROR_INVALID_FILTER_PROC 1427U
#define ERROR_HOOK_NEEDS_HMOD 1428U

/* Each type from WH_JOURNALRECORD on, as the trap names it; NULL for one that is built. */
static const char *const unbuilt[] = {
    "SetWindowsHookExA WH_JOURNALRECORD",
    "SetWindowsHookExA WH_JOURNALPLAYBACK",
    "SetWindowsHookExA WH_KEYBOARD",
    NULL,
    "SetWindowsHookExA WH_CALLWNDPROC",
    NULL,
    NULL,
    "SetWindowsHookExA WH_MOUSE",
    "SetWindowsHookExA WH_HARDWARE",
    "SetWindowsHookExA WH_DEBUG",
    "SetWindowsHookExA WH_SHELL",
    "SetWindowsHookExA WH_FOREGROUNDIDLE",
    "SetWindowsHookExA WH_CALLWNDPROCRET",
};

/*
 * A type Windows 95 does not number fails as it would (PROVISIONAL: NULL
 * with ERROR_INVALID_HOOK_FILTER), and so does a NULL procedure; a thread
 * that does not exist answers NULL, the last error kept (Q113HOOK,
 * no_thread). A WH_SYSMSGFILTER hook is every thread's, whatever thread is
 * named (PROVISIONAL). The module is not looked at.
 */
DWORD WINAPI u32_SetWindowsHookExA(LONG idHook, DWORD lpfn, DWORD hMod, DWORD dwThreadId)
{
    GuiCall call;

    (void) hMod;

    if (idHook < WH_FIRST || idHook > WH_LAST) {
        thread_set_last_error(ERROR_INVALID_HOOK_FILTER);
        return 0;
    }
    if (idHook >= 0 && unbuilt[idHook] != NULL) {
        process_unimplemented(unbuilt[idHook]);
    }
    if (lpfn == 0) {
        thread_set_last_error(ERROR_INVALID_FILTER_PROC);
        return 0;
    }
    if (dwThreadId != 0 && thread_find(dwThreadId) == NULL) {
        return 0;
    }

    bool own_threads_only = idHook == GUI_WH_CBT || idHook == GUI_WH_GETMESSAGE;

    /*
     * Every thread's needs the module its procedure is in, as Win32
     * documents (PROVISIONAL for Windows 95); with one, it would need that
     * module in every process, which nothing here does yet.
     */
    if (own_threads_only && dwThreadId == 0 && hMod == 0) {
        thread_set_last_error(ERROR_HOOK_NEEDS_HMOD);
        return 0;
    }
    if (own_threads_only &&
        (dwThreadId == 0 || thread_find(dwThreadId)->process != process_current())) {
        process_unimplemented(idHook == GUI_WH_CBT
                                  ? "SetWindowsHookExA WH_CBT on another process's thread"
                                  : "SetWindowsHookExA WH_GETMESSAGE on another process's thread");
    }

    gui_gateway_enter(&call, GuiOpHook);

    uint32_t thread = idHook == GUI_WH_SYSMSGFILTER ? 0 : dwThreadId;
    uint32_t handle = gui_hooks_install(&user32_desktop()->hooks, idHook, lpfn, call.context.pid,
                                        call.context.tid, thread);

    gui_gateway_leave(&call);

    if (handle == 0) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
    }

    return handle;
}

BOOL WINAPI u32_UnhookWindowsHookEx(DWORD hhk)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpHook);

    bool removed = gui_hooks_remove(&user32_desktop()->hooks, hhk);

    gui_gateway_leave(&call);

    if (!removed) {
        thread_set_last_error(ERROR_INVALID_HOOK_HANDLE);
    }

    return removed ? TRUE : FALSE;
}

/*
 * One hook's procedure, with a filter's three arguments. A hook another
 * process installed would need its module mapped into this one, which
 * nothing does yet: that ends this program as an unbuilt type does.
 */
static uint32_t call_hook_with(const GuiCall *call, const GuiHook *hook, uint32_t code,
                               uint32_t wparam, uint32_t lparam, const MSG *message)
{
    uint32_t procedure = hook->procedure;
    uint32_t arguments[3] = {code, wparam, lparam};
    uint32_t result = 0;
    bool called;

    if (hook->owner_pid != call->context.pid) {
        process_unimplemented("a message filter another process installed");
    }
    if (message != NULL) {
        called = gui_gateway_call_procedure_with(call, procedure, arguments, 3, message,
                                                 sizeof(*message), 2, &result);
    } else {
        called = gui_gateway_call_procedure(call, procedure, arguments, 3, &result);
    }
    if (!called) {
        process_abort("hook depth");
    }

    return result;
}

static uint32_t call_hook(const GuiCall *call, const GuiHook *hook, uint32_t code, uint32_t wparam,
                          uint32_t lparam)
{
    return call_hook_with(call, hook, code, wparam, lparam, NULL);
}

uint32_t user32_cbt(const GuiCall *call, uint32_t code, uint32_t wparam, uint32_t lparam,
                    const void *payload, uint32_t payload_size)
{
    const GuiHook *head = gui_hooks_first(&user32_desktop()->hooks, GUI_WH_CBT, call->context.tid);
    uint32_t arguments[3] = {code, wparam, lparam};
    uint32_t result = 0;
    bool called;

    if (head == NULL) {
        return 0;
    }
    if (payload != NULL) {
        called = gui_gateway_call_procedure_with(call, head->procedure, arguments, 3, payload,
                                                 payload_size, 2, &result);
    } else {
        called = gui_gateway_call_procedure(call, head->procedure, arguments, 3, &result);
    }
    if (!called) {
        process_abort("hook depth");
    }

    return result;
}

/*
 * What the hooks write into the message is what the thread is given, a WM_QUIT
 * too (Q113HOOK, change); GetMessage's answer is decided after them
 * (PROVISIONAL). wParam is PM_REMOVE or PM_NOREMOVE (PROVISIONAL: PM_NOYIELD,
 * which a program may add, is left out).
 */
void user32_hook_message(const GuiCall *call, MSG *message, bool removed)
{
    const GuiHook *head =
        gui_hooks_first(&user32_desktop()->hooks, GUI_WH_GETMESSAGE, call->context.tid);

    if (head == NULL) {
        return;
    }

    uint32_t address = process_call_user_payload_address(sizeof(*message));

    (void) call_hook_with(call, head, HC_ACTION, removed ? PM_REMOVE : PM_NOREMOVE, 0, message);
    (void) process_copy_in(message, (const void *) (uintptr_t) address, sizeof(*message));
}

/*
 * Windows 95's own loops take their input as a program does, through
 * WH_GETMESSAGE's hooks. What such a hook writes into the message is not
 * followed in these loops, which keep to the record. Both are PROVISIONAL.
 */
bool user32_filter_record(const GuiCall *call, const GuiInputRecord *record, uint32_t hwnd,
                          uint32_t code)
{
    MSG message;
    MSG shown;

    user32_message_of_record(record, hwnd, &message);
    shown = message;
    user32_hook_message(call, &shown, true);

    return user32_filter_message(call, &message, code);
}

bool user32_filter_message(const GuiCall *call, const MSG *message, uint32_t code)
{
    const GuiHook *head =
        gui_hooks_first(&user32_desktop()->hooks, GUI_WH_SYSMSGFILTER, call->context.tid);

    if (head != NULL && call_hook_with(call, head, code, 0, 0, message) != 0) {
        return true;
    }

    head = gui_hooks_first(&user32_desktop()->hooks, GUI_WH_MSGFILTER, call->context.tid);

    return head != NULL && call_hook_with(call, head, code, 0, 0, message) != 0;
}

void user32_message_of_record(const GuiInputRecord *record, uint32_t hwnd, MSG *message_out)
{
    memset(message_out, 0, sizeof(*message_out));
    message_out->hwnd = hwnd;
    message_out->message = record->message;
    message_out->time = record->time;
    message_out->pt.x = record->x;
    message_out->pt.y = record->y;
    if (gui_keyboard_is_key_message(record->message)) {
        message_out->wParam = record->vk;
        message_out->lParam = record->lparam;
    } else {
        message_out->wParam = record->keys;
        message_out->lParam =
            ((uint32_t) (uint16_t) record->x) | ((uint32_t) (uint16_t) record->y << 16);
    }
}

bool user32_call_msg_filter(const GuiCall *call, uint32_t message_address, uint32_t code)
{
    const GuiHook *head =
        gui_hooks_first(&user32_desktop()->hooks, GUI_WH_SYSMSGFILTER, call->context.tid);

    if (head != NULL && call_hook(call, head, code, 0, message_address) != 0) {
        return true;
    }

    head = gui_hooks_first(&user32_desktop()->hooks, GUI_WH_MSGFILTER, call->context.tid);

    return head != NULL && call_hook(call, head, code, 0, message_address) != 0;
}

/*
 * The system's filters, then the thread's; the code and the message go to
 * each as they are (Q43USER, msgfilter: FALSE with none, TRUE once a
 * filter answers 1, which was handed the code 0x1234 and the program's own
 * MSG).
 */
BOOL WINAPI u32_CallMsgFilterA(const MSG *lpMsg, LONG nCode)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMsgFilter);

    bool taken = user32_call_msg_filter(&call, (uint32_t) (uintptr_t) lpMsg, (uint32_t) nCode);

    gui_gateway_leave(&call);

    return taken ? TRUE : FALSE;
}

/* The next hook on the caller's chain, or 0 past its end or for a handle that names none. */
LONG WINAPI u32_CallNextHookEx(DWORD hhk, LONG nCode, DWORD wParam, LONG lParam)
{
    GuiCall call;
    LONG answer = 0;

    gui_gateway_enter(&call, GuiOpMsgFilter);

    const GuiHook *next = gui_hooks_after(&user32_desktop()->hooks, hhk, call.context.tid);

    if (next != NULL) {
        answer = (LONG) call_hook(&call, next, (uint32_t) nCode, wParam, (uint32_t) lParam);
    }

    gui_gateway_leave(&call);

    return answer;
}
