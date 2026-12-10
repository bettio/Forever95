/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_handlers.h"

#define THUNKS_BASE 0x10000000U

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static Vm vm;
static uint16_t stack;
static uint32_t call_args[5];
static uint32_t calls;
static uint32_t defaults;
static GuestRegs seen;
static uint16_t seen_words[7];

static uint32_t proc32(void *context, uint32_t slot)
{
    (void) context;
    return THUNKS_BASE + slot * 16U;
}

static bool proc32_slot(void *context, uint32_t address, uint32_t *slot_out)
{
    (void) context;
    if (address < THUNKS_BASE || address >= THUNKS_BASE + W16_PROCS32 * 16U) {
        return false;
    }
    *slot_out = (address - THUNKS_BASE) / 16U;
    return true;
}

static uint32_t call_proc(void *context, uint32_t proc, uint32_t hwnd, uint32_t message,
                          uint32_t wparam, uint32_t lparam)
{
    (void) context;
    calls++;
    call_args[0] = proc;
    call_args[1] = hwnd;
    call_args[2] = message;
    call_args[3] = wparam;
    call_args[4] = lparam;
    return 0x5555AAAAU;
}

static uint32_t default_proc(void *context, uint32_t hwnd, uint32_t message, uint32_t wparam,
                             uint32_t lparam)
{
    (void) context;
    (void) hwnd;
    (void) message;
    (void) wparam;
    (void) lparam;
    defaults++;
    return 0x0BADU;
}

static bool is_window(void *context, uint32_t hwnd)
{
    (void) context;
    return hwnd == 0x00030286U;
}

static bool find_window(void *context, uint16_t low, uint32_t *hwnd_out)
{
    (void) context;
    (void) low;
    (void) hwnd_out;
    return false;
}

static void said(void *context, const char *name)
{
    (void) context;
    (void) name;
}

static const W16Os os = {
    .stub = said,
    .is_window = is_window,
    .find_window = find_window,
    .proc32 = proc32,
    .proc32_slot = proc32_slot,
    .call_proc = call_proc,
    .default_proc = default_proc,
};

/* The callee: what it was called with, and DX:AX 2222h:1111h back. */
static void callee(Vm *machine, GuestRegs *regs)
{
    seen = *regs;
    for (uint32_t at = 0; at < 7U; at++) {
        (void) cpu_read16(machine, regs->ss, (regs->esp & 0xFFFFU) + at * 2U, &seen_words[at]);
    }
    regs->eax = 0x1111U;
    regs->edx = 0x2222U;
}

static const VmhostFakeStep returns[] = {
    {CpuStepReturned, {0, 0, 0}, 0, callee},
};

static void start(void)
{
    uint32_t base = 0;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    memset(&host, 0, sizeof(host));
    w16_global_start(&global, &vm);
    host.vm = &vm;
    host.global = &global;
    host.os = &os;
    host.task.hinstance = 0x0126;
    host.thunk_entries = (CpuEntries) {0x003F, 8, 6, W16_ENTRY_INDEX(W16_ENTRY_THUNKS, 0), 256};
    vm.callouts_context = &host;
    vm.return_cs = 0x001F;
    if (vm.backend->memory_reserve(&vm, 0x1000, &base) && cpu_selectors_alloc(&vm, 1, &stack)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

        (void) cpu_segments_set(&vm, stack, 1, &descriptor);
    }
    vm.stack_ss = stack;
    vm.stack_esp = 0x0800;
    calls = 0;
    defaults = 0;
}

/* One thunk a procedure and kind, made once; a thunk handed back is unwrapped, both ways. */
static void test_thunks(void)
{
    uint32_t window;
    uint32_t far;

    start();
    window = w16_proc32(&host, 0x00170100, W16ProcWindow);
    host_expect_u32("a window procedure's thunk", window, THUNKS_BASE);
    host_expect_u32("made once", w16_proc32(&host, 0x00170100, W16ProcWindow), THUNKS_BASE);
    host_expect_u32("a dialog procedure's another", w16_proc32(&host, 0x00170100, W16ProcDialog),
                    THUNKS_BASE + 16U);
    host_expect_u32("a thunk handed back is its procedure", w16_proc16(&host, window), 0x00170100);
    host_expect_u32("0 stays 0", w16_proc32(&host, 0, W16ProcWindow), 0);

    far = w16_proc16(&host, 0x77770000);
    host_expect_u32("a 32-bit procedure's THUNK entry", far, 0x003F0008);
    host_expect_u32("made once", w16_proc16(&host, 0x77770000), 0x003F0008);
    host_expect_u32("another's the next", w16_proc16(&host, 0x77770010), 0x003F000E);
    host_expect_u32("an entry handed back is its procedure", w16_proc32(&host, far, W16ProcWindow),
                    0x77770000);
}

/*
 * A 16-bit procedure called on the task's stack, below the innermost
 * entry's caller, with AX and DS its DGROUP, as a Pascal caller pushes
 * (hWnd, msg, wParam, lParam); a window procedure answers DX:AX, a dialog
 * procedure AX alone; with no entry in progress, no 16-bit code is called.
 */
static void test_call(void)
{
    uint32_t window;
    uint32_t dialog;

    start();
    window = w16_proc32(&host, 0x00170100, W16ProcWindow) - THUNKS_BASE;
    dialog = (w16_proc32(&host, 0x00170200, W16ProcDialog) - THUNKS_BASE) / 16U;
    window /= 16U;
    host.live_entries = 1;
    fake.steps = returns;
    fake.count = 1;
    fake.taken = 0;
    host_expect_u32("a window procedure answers DX:AX",
                    w16_proc_call(&host, window, 0x00030286, 0x0401, 0x00051234, 0x11223344),
                    0x22221111);
    host_expect_u32("AX its DGROUP", seen.eax & 0xFFFFU, 0x0127);
    host_expect_u32("DS too", seen.ds, 0x0127);
    host_expect_u32("on the task's stack", seen.ss, stack);
    host_expect_u32("below the entry's caller", seen.esp & 0xFFFFU, 0x0800 - 14U);
    host_expect_u32("lParam's low word", seen_words[2], 0x3344);
    host_expect_u32("lParam's high word", seen_words[3], 0x1122);
    host_expect_u32("wParam cut", seen_words[4], 0x1234);
    host_expect_u32("the message", seen_words[5], 0x0401);
    host_expect_u32("the window's low word", seen_words[6], 0x0286);

    fake.taken = 0;
    host_expect_u32("a dialog procedure answers AX alone",
                    w16_proc_call(&host, dialog, 0x00030286, 0x0110, 0, 0), 0x1111);

    host.live_entries = 0;
    host_expect_u32("no entry in progress: DefWindowProc's answer",
                    w16_proc_call(&host, window, 0x00030286, 0x000F, 0, 0), 0x0BAD);
    host_expect_u32("a dialog's: FALSE", w16_proc_call(&host, dialog, 0x00030286, 0x0110, 0, 0), 0);
    host_expect_u32("no 16-bit code called", fake.taken, 1);
}

/* A THUNK entry calls its 32-bit procedure with the window widened, and returns as Pascal does. */
static void test_thunk_entry(void)
{
    static const uint16_t words[] = {0x0286, 0x0401, 0x1234, 0x1122, 0x3344};
    GuestRegs regs;

    start();
    (void) w16_window16(&host, 0x00030286);
    (void) w16_proc16(&host, 0x77770000);
    memset(&regs, 0, sizeof(regs));
    regs.ss = stack;
    regs.esp = 0x0800;
    for (uint32_t at = 0; at < 5U; at++) {
        (void) cpu_push16(&vm, &regs, words[at]);
    }
    (void) cpu_push16(&vm, &regs, 0x0017);
    (void) cpu_push16(&vm, &regs, 0x1234);
    host_expect("the entry goes on", w16_thunk_entry(&host, 0, &regs) == CpuGoOn);
    host_expect_u32("its procedure called", calls, 1);
    host_expect_u32("that procedure", call_args[0], 0x77770000);
    host_expect_u32("the window widened", call_args[1], 0x00030286);
    host_expect_u32("the message", call_args[2], 0x0401);
    host_expect_u32("wParam", call_args[3], 0x1234);
    host_expect_u32("lParam", call_args[4], 0x11223344);
    host_expect_u32("its answer in AX", regs.eax & 0xFFFFU, 0xAAAA);
    host_expect_u32("and DX", regs.edx & 0xFFFFU, 0x5555);
    host_expect_u32("back at its caller", regs.eip, 0x1234);
    host_expect_u32("its arguments dropped", regs.esp, 0x0800);
}

void test_w16_proc(void)
{
    test_thunks();
    test_call();
    test_thunk_entry();
}
