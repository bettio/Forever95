/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_hook.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * Hooks. The message filters are built: WH_MSGFILTER on one thread's chain
 * or every thread's, and WH_SYSMSGFILTER on every thread's, which
 * CallMsgFilterA calls and the window system's own modal loops will. Any
 * other type Windows 95 has ends the program that asks for it, as RtlUnwind
 * does (ADR-026): a program that sets a hook counts on it being called, and
 * one never called would fail it later and somewhere else. Each type is
 * built, measured first, with the program that needs it.
 */

/* The types Windows 95 numbers, from WH_MSGFILTER to WH_CALLWNDPROCRET. */
#define WH_FIRST (-1)
#define WH_LAST 12

#define ERROR_INVALID_HOOK_HANDLE 1404U
#define ERROR_INVALID_HOOK_FILTER 1426U
#define ERROR_INVALID_FILTER_PROC 1427U

/* Each type from WH_JOURNALRECORD on, as the trap names it; NULL for one that is built. */
static const char *const unbuilt[] = {
    "SetWindowsHookExA WH_JOURNALRECORD",
    "SetWindowsHookExA WH_JOURNALPLAYBACK",
    "SetWindowsHookExA WH_KEYBOARD",
    "SetWindowsHookExA WH_GETMESSAGE",
    "SetWindowsHookExA WH_CALLWNDPROC",
    "SetWindowsHookExA WH_CBT",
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
 * with ERROR_INVALID_HOOK_FILTER), and so does a NULL procedure or a
 * thread that does not exist. A WH_SYSMSGFILTER hook is every thread's,
 * whatever thread is named (PROVISIONAL). The module is not looked at.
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
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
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
static uint32_t call_hook(const GuiCall *call, const GuiHook *hook, uint32_t code, uint32_t wparam,
                          uint32_t lparam)
{
    uint32_t procedure = hook->procedure;
    uint32_t arguments[3] = {code, wparam, lparam};
    uint32_t result = 0;

    if (hook->owner_pid != call->context.pid) {
        process_unimplemented("a message filter another process installed");
    }
    if (!gui_gateway_call_procedure(call, procedure, arguments, 3, &result)) {
        process_abort("hook depth");
    }

    return result;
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
