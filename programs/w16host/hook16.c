/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's hooks for 16-bit code, over USER32's. A task's hooks of one kind are
 * a chain kept here, newest first, under one 32-bit hook of that kind, which
 * stands while the chain has any. What USER32 shows that hook is copied once,
 * for the newest; each hook passes it on as it likes, and past the oldest the
 * call goes on along USER32's own chain. A hook asked for every task is this
 * task's alone (PROVISIONAL). SetWindowsHook answers a hook's handle, as
 * SetWindowsHookEx does, and DefHookProc goes on from one (run.w16_hook).
 *
 * STAND-IN: USER32 has no WH_CALLWNDPROC, which sees what is sent to every
 * window of the task before its procedure does, and may change it or put
 * another procedure there (run.w16_sent). The thunks of 16-bit procedures show
 * it here (proc16.c). A control's procedure is USER32's own, so while there is
 * such a hook a thunk stands before it too: from the start for a window that
 * USER32's WH_CBT hook tells of, from the hook's coming to its going for the
 * others. What a loop dispatches is not sent: USER32's WH_GETMESSAGE hook
 * tells what each takes from the queue, one inside USER32 too.
 *
 * STAND-IN: USER32 has no WH_KEYBOARD either, which hears of a key as a loop
 * takes it or looks at it, and may keep it back (run.w16_keyhook). It stands
 * under a WH_GETMESSAGE hook of its own: a key kept back becomes a message of
 * no meaning there, which the host's own loops then pass over.
 */

#include "w16_win32.h"

#include "dos_calls.h"

typedef struct Hook16 Hook16;

struct Hook16
{
    Hook16 *next;
    uint32_t proc;
    uint32_t handle;
};

typedef struct
{
    int kind;
    /* The hook of USER32's that it stands under, and what that calls. */
    int kind32;
    HOOKPROC proc32;
    HHOOK hook32;
    Hook16 *newest;
} HookChain;

/* What USER32 is showing a chain, for the call to go on with past the oldest hook. */
typedef struct
{
    const HookChain *chain;
    int code;
    WPARAM wparam;
    LPARAM lparam;
} Shown;

static LRESULT WINAPI filter_called(int code, WPARAM wparam, LPARAM lparam);
static LRESULT WINAPI system_filter_called(int code, WPARAM wparam, LPARAM lparam);
static LRESULT WINAPI message_called(int code, WPARAM wparam, LPARAM lparam);
static LRESULT WINAPI training_called(int code, WPARAM wparam, LPARAM lparam);
static LRESULT WINAPI window_called(int code, WPARAM wparam, LPARAM lparam);
static LRESULT WINAPI key_called(int code, WPARAM wparam, LPARAM lparam);

static HookChain chains[] = {
    {WH_MSGFILTER, WH_MSGFILTER, filter_called, NULL, NULL},
    {WH_SYSMSGFILTER, WH_SYSMSGFILTER, system_filter_called, NULL, NULL},
    {WH_GETMESSAGE, WH_GETMESSAGE, message_called, NULL, NULL},
    {WH_CBT, WH_CBT, training_called, NULL, NULL},
    {WH_CALLWNDPROC, WH_CBT, window_called, NULL, NULL},
    {WH_KEYBOARD, WH_GETMESSAGE, key_called, NULL, NULL},
};

#define CHAINS (sizeof(chains) / sizeof(chains[0]))

static W16Host *hooks_host;
static HHOOK taken_hook;
static Shown shown;
static uint32_t handles_given;
static uint32_t filter_answer;
/* Whether the message the last loop took is a key that a hook kept back. */
static bool key_kept_back;

static HookChain *chain_of(int kind)
{
    for (uint32_t index = 0; index < CHAINS; index++) {
        if (chains[index].kind == kind) {
            return &chains[index];
        }
    }

    return NULL;
}

/* Calls a hook as 16-bit code calls one: (code, wParam, lParam), on @p regs' stack. */
static uint32_t call_hook(W16Host *host, const GuestRegs *regs, const Hook16 *hook, uint16_t code,
                          uint16_t wparam, uint32_t lparam)
{
    const W16Callback callback = w16_callback(host, regs, hook->proc, 0);
    const uint16_t words[4] = {code, wparam, (uint16_t) (lparam >> 16), (uint16_t) lparam};

    return w16_call_back(&callback, words, 4);
}

/* The chain's turn: its newest hook, with a 16-bit copy of what USER32 shows. */
static LRESULT chain_called(const HookChain *chain, int code, WPARAM wparam, LPARAM lparam)
{
    W16Host *host = hooks_host;
    const Shown outer = shown;
    GuestRegs regs = {0};
    uint16_t wparam16 = (uint16_t) wparam;
    uint32_t lparam16 = 0;
    uint32_t answer;
    bool copied;

    regs.ss = host->vm->stack_ss;
    regs.esp = host->vm->stack_esp;
    copied =
        chain->newest != NULL && host->live_entries != 0 && !host->boxing &&
        (chain->kind == WH_CBT ? w16_training_to16(host, (uint32_t) code, (uint32_t) wparam,
                                                   (uint32_t) lparam, &regs, &wparam16, &lparam16)
                               : w16_filtered_to16(host, (uint32_t) lparam, &regs, &lparam16));
    if (!copied) {
        return CallNextHookEx(chain->hook32, code, wparam, lparam);
    }
    shown = (Shown) {chain, code, wparam, lparam};
    answer = call_hook(host, &regs, chain->newest, (uint16_t) code, wparam16, lparam16);
    shown = outer;
    if (chain->kind == WH_GETMESSAGE) {
        (void) w16_filtered_back(host, lparam16, (uint32_t) lparam);
    } else if (chain->kind != WH_CBT) {
        filter_answer = answer;
    }

    return (LRESULT) answer;
}

static LRESULT WINAPI filter_called(int code, WPARAM wparam, LPARAM lparam)
{
    return chain_called(chain_of(WH_MSGFILTER), code, wparam, lparam);
}

static LRESULT WINAPI system_filter_called(int code, WPARAM wparam, LPARAM lparam)
{
    return chain_called(chain_of(WH_SYSMSGFILTER), code, wparam, lparam);
}

static LRESULT WINAPI message_called(int code, WPARAM wparam, LPARAM lparam)
{
    return chain_called(chain_of(WH_GETMESSAGE), code, wparam, lparam);
}

static LRESULT WINAPI training_called(int code, WPARAM wparam, LPARAM lparam)
{
    return chain_called(chain_of(WH_CBT), code, wparam, lparam);
}

/* The task's window @p hwnd shows the WH_CALLWNDPROC hook what it is sent, or (@p shows FALSE) its
 * 32-bit procedure stands there alone again. */
static void watch(HWND hwnd, LPARAM shows)
{
    uint32_t proc32 = (uint32_t) GetWindowLongA(hwnd, GWL_WNDPROC);
    uint32_t wanted = shows != FALSE
                          ? w16_proc_shown(hooks_host, proc32)
                          : w16_proc32(hooks_host, w16_proc16(hooks_host, proc32), W16ProcWindow);

    if (wanted != 0 && wanted != proc32) {
        (void) SetWindowLongA(hwnd, GWL_WNDPROC, (LONG) wanted);
    }
}

void w16_watch_window(HWND hwnd)
{
    if (hooks_host != NULL && hooks_host->show_sent != NULL && w16_is_own_window(hwnd)) {
        watch(hwnd, TRUE);
    }
}

static BOOL WINAPI watch_child(HWND hwnd, LPARAM shows)
{
    watch(hwnd, shows);

    return TRUE;
}

static BOOL WINAPI watch_all(HWND hwnd, LPARAM shows)
{
    watch(hwnd, shows);
    (void) EnumChildWindows(hwnd, watch_child, shows);

    return TRUE;
}

/* A window being made, before it hears anything. */
static LRESULT WINAPI window_called(int code, WPARAM wparam, LPARAM lparam)
{
    if (code == HCBT_CREATEWND) {
        watch((HWND) wparam, TRUE);
    }

    return CallNextHookEx(chain_of(WH_CALLWNDPROC)->hook32, code, wparam, lparam);
}

/* A message a loop has, which it dispatches next. */
static LRESULT WINAPI taken_called(int code, WPARAM wparam, LPARAM lparam)
{
    if (wparam == PM_REMOVE) {
        w16_dispatches(hooks_host, (const MSG *) lparam);
    }

    return CallNextHookEx(taken_hook, code, wparam, lparam);
}

/*
 * Whether a message is a key's for the hooks: of the devices', not one that a
 * program posted. Once taken, such a key is as its message says; one posted as
 * let go, or only looked at, cannot be told from it (PROVISIONAL).
 */
static bool is_typed(const MSG *message, bool taken)
{
    bool down = message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN;
    bool up = message->message == WM_KEYUP || message->message == WM_SYSKEYUP;

    return (down || up) && (!taken || (GetKeyState((int) message->wParam) < 0) == down);
}

/*
 * A message a loop takes or, not removing it, looks at: a key's for the
 * hooks. One that is only looked at stays, whatever they answer (PROVISIONAL).
 */
static LRESULT WINAPI key_called(int code, WPARAM wparam, LPARAM lparam)
{
    const HookChain *chain = chain_of(WH_KEYBOARD);
    W16Host *host = hooks_host;
    MSG *message = (MSG *) lparam;
    bool taken = wparam == PM_REMOVE;
    GuestRegs regs = {0};

    if (code == HC_ACTION && chain->newest != NULL && host->live_entries != 0 && !host->boxing &&
        is_typed(message, taken)) {
        regs.ss = host->vm->stack_ss;
        regs.esp = host->vm->stack_esp;
        if (call_hook(host, &regs, chain->newest, taken ? HC_ACTION : HC_NOREMOVE,
                      (uint16_t) message->wParam, (uint32_t) message->lParam) != 0 &&
            taken) {
            message->message = WM_NULL;
            key_kept_back = true;
        }
    }

    return CallNextHookEx(chain->hook32, code, wparam, lparam);
}

bool w16_kept_back(const MSG *message)
{
    bool kept = message->message == WM_NULL && key_kept_back;

    if (kept) {
        key_kept_back = false;
    }

    return kept;
}

/* W16Host's show_sent. What is not the window's own procedure was called by another, not sent to.
 */
static uint32_t show_sent(W16Host *host, GuestRegs *stack, uint32_t hwnd, uint32_t proc32,
                          W16Message *told)
{
    const HookChain *chain = chain_of(WH_CALLWNDPROC);
    HWND window = (HWND) (uintptr_t) hwnd;
    uint32_t far;

    if (chain->newest == NULL || (uint32_t) GetWindowLongA(window, GWL_WNDPROC) != proc32 ||
        !w16_sent_to16(host, told, stack, &far)) {
        return proc32;
    }
    (void) call_hook(host, stack, chain->newest, HC_ACTION, 0, far);
    w16_sent_back(host, far, told);

    return (uint32_t) GetWindowLongA(window, GWL_WNDPROC);
}

/* A chain's first hook is there, and its last is gone: USER32's comes and goes. */
static bool chain_begins(W16Host *host, HookChain *chain)
{
    hooks_host = host;
    chain->hook32 = SetWindowsHookExA(chain->kind32, chain->proc32, NULL, GetCurrentThreadId());
    if (chain->hook32 != NULL && chain->kind == WH_CALLWNDPROC) {
        taken_hook = SetWindowsHookExA(WH_GETMESSAGE, taken_called, NULL, GetCurrentThreadId());
        host->show_sent = show_sent;
        (void) EnumThreadWindows(GetCurrentThreadId(), watch_all, TRUE);
    }

    return chain->hook32 != NULL;
}

static void chain_ends(HookChain *chain)
{
    (void) UnhookWindowsHookEx(chain->hook32);
    chain->hook32 = NULL;
    if (chain->kind == WH_CALLWNDPROC) {
        (void) UnhookWindowsHookEx(taken_hook);
        hooks_host->show_sent = NULL;
        (void) EnumThreadWindows(GetCurrentThreadId(), watch_all, FALSE);
    }
}

/*
 * A new hook's handle, or 0. A kind USER32 has not built ends the program
 * there, by its name; a number that is no kind is answered as USER32 answers it.
 */
static uint32_t set_hook(W16Host *host, int kind, uint32_t proc)
{
    HookChain *chain = chain_of(kind);
    Hook16 *hook;

    if (chain == NULL) {
        (void) SetWindowsHookExA(kind, filter_called, NULL, GetCurrentThreadId());
        return 0;
    }
    hook = proc != 0 ? HeapAlloc(GetProcessHeap(), 0, sizeof(*hook)) : NULL;
    if (hook == NULL) {
        return 0;
    }
    if (chain->hook32 == NULL && !chain_begins(host, chain)) {
        (void) HeapFree(GetProcessHeap(), 0, hook);
        return 0;
    }
    handles_given++;
    hook->proc = proc;
    hook->handle = handles_given << 16 | 1U;
    hook->next = chain->newest;
    chain->newest = hook;

    return hook->handle;
}

/* The hook of @p handle, or of @p proc when that is given, leaves its chain. */
static bool unset_hook(HookChain *chain, uint32_t handle, uint32_t proc)
{
    Hook16 **link = &chain->newest;

    while (*link != NULL && (proc != 0 ? (*link)->proc != proc : (*link)->handle != handle)) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        Hook16 *hook = *link;

        *link = hook->next;
        (void) HeapFree(GetProcessHeap(), 0, hook);
        if (chain->newest == NULL) {
            chain_ends(chain);
        }
        return true;
    }

    return false;
}

/* The hook after @p handle's with the same parameters, or USER32's own chain past the oldest. */
static uint32_t call_next(W16Host *host, const GuestRegs *regs, uint32_t handle, uint16_t code,
                          uint16_t wparam, uint32_t lparam)
{
    for (uint32_t index = 0; index < CHAINS; index++) {
        const Hook16 *hook = chains[index].newest;

        while (hook != NULL && hook->handle != handle) {
            hook = hook->next;
        }
        if (hook != NULL && hook->next != NULL) {
            return call_hook(host, regs, hook->next, code, wparam, lparam);
        }
        if (hook != NULL && shown.chain == &chains[index]) {
            return (uint32_t) CallNextHookEx(chains[index].hook32, shown.code, shown.wparam,
                                             shown.lparam);
        }
    }

    return 0;
}

/* SetWindowsHook(nFilterType, lpFilterFunc). */
cpu_next_t u16_SetWindowsHook(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs,
                  set_hook(host, (int16_t) w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* SetWindowsHookEx(idHook, lpfn, hInstance, hTask). */
cpu_next_t u16_SetWindowsHookEx(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs,
                  set_hook(host, (int16_t) w16_arg16(host, regs, 8), w16_arg32(host, regs, 4)));

    return CpuGoOn;
}

/* UnhookWindowsHook(nCode, lpFilterFunc). */
cpu_next_t u16_UnhookWindowsHook(W16Host *host, GuestRegs *regs)
{
    HookChain *chain = chain_of((int16_t) w16_arg16(host, regs, 4));
    uint32_t proc = w16_arg32(host, regs, 0);

    w16_set_ax(regs, chain != NULL && proc != 0 && unset_hook(chain, 0, proc) ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t u16_UnhookWindowsHookEx(W16Host *host, GuestRegs *regs)
{
    uint32_t handle = w16_arg32(host, regs, 0);
    bool unset = false;

    for (uint32_t index = 0; !unset && index < CHAINS; index++) {
        unset = unset_hook(&chains[index], handle, 0);
    }
    w16_set_ax(regs, unset ? 1U : 0U);

    return CpuGoOn;
}

/* DefHookProc(code, wParam, lParam, lplpfnNextHook): the hook after the one kept there. */
cpu_next_t u16_DefHookProc(W16Host *host, GuestRegs *regs)
{
    uint32_t kept_far = w16_arg32(host, regs, 0);
    uint32_t handle = 0;

    (void) cpu_read(host->vm, (uint16_t) (kept_far >> 16), kept_far & DOS_OFFSET_MASK, &handle,
                    sizeof(handle));
    w16_set_dx_ax(regs, call_next(host, regs, handle, w16_arg16(host, regs, 10),
                                  w16_arg16(host, regs, 8), w16_arg32(host, regs, 4)));

    return CpuGoOn;
}

/* CallNextHookEx(hHook, nCode, wParam, lParam). */
cpu_next_t u16_CallNextHookEx(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, call_next(host, regs, w16_arg32(host, regs, 8), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/*
 * CallMsgFilter(lpMsg, nCode): the filters' own answer, which USER32's call
 * makes a TRUE of. A message that cannot cross is shown to none (PROVISIONAL).
 */
cpu_next_t u16_CallMsgFilter(W16Host *host, GuestRegs *regs)
{
    int code = (int16_t) w16_arg16(host, regs, 0);
    MSG message;
    uint16_t answer = 0;

    if (w16_read_msg(host, w16_arg32(host, regs, 2), &message)) {
        filter_answer = 1;
        answer = CallMsgFilterA(&message, code) ? (uint16_t) filter_answer : 0U;
    }
    w16_set_ax(regs, answer);

    return CpuGoOn;
}
