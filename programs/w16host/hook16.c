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

static HookChain chains[] = {
    {WH_MSGFILTER, filter_called, NULL, NULL},
    {WH_SYSMSGFILTER, system_filter_called, NULL, NULL},
    {WH_GETMESSAGE, message_called, NULL, NULL},
    {WH_CBT, training_called, NULL, NULL},
};

#define CHAINS (sizeof(chains) / sizeof(chains[0]))

static W16Host *hooks_host;
static Shown shown;
static uint32_t handles_given;
static uint32_t filter_answer;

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
    hooks_host = host;
    if (chain->hook32 == NULL) {
        chain->hook32 = SetWindowsHookExA(kind, chain->proc32, NULL, GetCurrentThreadId());
    }
    if (chain->hook32 == NULL) {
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
            (void) UnhookWindowsHookEx(chain->hook32);
            chain->hook32 = NULL;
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
