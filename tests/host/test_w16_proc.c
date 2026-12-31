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

static uint32_t fault_vector;
static GuestRegs fault_regs;

static cpu_next_t fault_answer(void *context, uint32_t vector, GuestRegs *regs)
{
    (void) context;
    fault_vector = vector;
    fault_regs = *regs;

    return CpuStop;
}

static const W16Os os = {
    .fault_answer = fault_answer,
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

/*
 * A fault told to the program's own routine: the routine is entered on the
 * faulting code's stack, over its return address, AX, the number and an
 * interrupt's three words; and once it has returned, the fault is as it was
 * and is answered as one that nobody takes.
 */
static void test_fault_told(void)
{
    static const uint16_t frame[] = {
        8 + W16_ENTRY_FAULT_BACK * 6U, 0x003F, 0x0064, 13, 0, 0x1234, 0x000F, 0x0246};
    GuestRegs regs = {0};
    GuestRegs before;

    start();
    regs.ss = stack;
    regs.esp = 0x0700;
    regs.cs = 0x000F;
    regs.eip = 0x1234;
    regs.eflags = 0x0246;
    regs.eax = 0xABCD0064U;
    before = regs;
    host_expect("with no routine nobody is told", !w16_fault_told(&host, &regs, 13));
    host.fault_routine = 0x00170300;
    host_expect("told", w16_fault_told(&host, &regs, 13));
    host_expect_u32("at the routine", (uint32_t) regs.cs << 16 | regs.eip, 0x00170300);
    host_expect_u32("eight words further down", regs.esp, 0x06F0);
    for (uint32_t at = 0; at < sizeof(frame) / sizeof(frame[0]); at++) {
        uint16_t word = 0;

        (void) cpu_read16(&vm, stack, 0x06F0 + at * 2U, &word);
        host_expect_u32("a word of what it finds", word, frame[at]);
    }

    /* RETF has taken the return address; what the routine did to AX does not count. */
    regs.esp += 4U;
    regs.eax = 0xABCD5555U;
    regs.cs = 0x003F;
    regs.eip = 0;
    host_expect("back, it is answered",
                w16_thunk_entry(&host, W16_ENTRY_FAULT_BACK, &regs) == CpuStop);
    host_expect_u32("by its number", fault_vector, 13);
    host_expect("where and as it was", memcmp(&fault_regs, &before, sizeof(before)) == 0);

    regs = before;
    regs.esp = 6;
    before = regs;
    host_expect("no room for the words: nobody is told", !w16_fault_told(&host, &regs, 13));
    host_expect("and nothing changes", memcmp(&regs, &before, sizeof(before)) == 0);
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

/* What the hook of these tests was shown, how often, what it makes of it and whose the window's
 * procedure is then. */
static W16Message shown;
static uint32_t shows;
static uint32_t shown_proc;
static uint32_t left_wparam;
static uint32_t left_proc;

static uint32_t show(W16Host *machine, GuestRegs *stack_regs, uint32_t hwnd, uint32_t proc,
                     W16Message *told)
{
    (void) machine;
    (void) stack_regs;
    (void) hwnd;
    shows++;
    shown = *told;
    shown_proc = proc;
    if (left_wparam != 0) {
        told->wparam = left_wparam;
    }

    return left_proc;
}

static uint32_t slot_of(uint32_t thunk)
{
    return (thunk - THUNKS_BASE) / 16U;
}

/* A 32-bit procedure behind a thunk, which 16-bit code never notices. */
static void test_shown_thunk(void)
{
    uint32_t thunk;
    uint32_t window;

    start();
    thunk = w16_proc_shown(&host, 0x77770000);
    host_expect_u32("a thunk before it", thunk, THUNKS_BASE);
    host_expect_u32("made once", w16_proc_shown(&host, 0x77770000), thunk);
    host_expect_u32("none before that thunk", w16_proc_shown(&host, thunk), thunk);
    window = w16_proc32(&host, 0x00170100, W16ProcWindow);
    host_expect_u32("nor before a 16-bit procedure's", w16_proc_shown(&host, window), window);
    host_expect_u32("16-bit code knows the procedure", w16_proc16(&host, thunk),
                    w16_proc16(&host, 0x77770000));
    host_expect_u32("and gives that back",
                    w16_proc32(&host, w16_proc16(&host, thunk), W16ProcWindow), 0x77770000);
    host.live_entries = 1;
    fake.taken = 0;
    host_expect_u32(
        "called with no hook, it is the procedure",
        w16_proc_call(&host, slot_of(thunk), 0x00030286, 0x0401, 0x00051234, 0x11223344),
        0x5555AAAA);
    host_expect("as it was called", calls == 1 && call_args[0] == 0x77770000 &&
                                        call_args[1] == 0x00030286 && call_args[2] == 0x0401 &&
                                        call_args[3] == 0x00051234 && call_args[4] == 0x11223344);
    host.live_entries = 0;
    (void) w16_proc_call(&host, slot_of(thunk), 0x00030286, 0x000F, 0, 0);
    host_expect("with no entry in progress too", calls == 2 && defaults == 0);
    host_expect_u32("no 16-bit code called", fake.taken, 0);
}

/*
 * What is sent to a window goes past the hook, which may change it, to the
 * procedure that is the window's then: the same, another, or none any more.
 * What a loop dispatches does not, nor what a dialog's procedure is asked.
 */
static void test_hooked(void)
{
    uint32_t thunk;
    uint32_t control;
    W16Sending sending = {NULL, {0x0286, 0x0401, 1, 2}, {0x00030286, 0x0401, 1, 2}, false};

    start();
    thunk = w16_proc32(&host, 0x00170100, W16ProcWindow);
    control = w16_proc_shown(&host, 0x77770000);
    host.live_entries = 1;
    host.show_sent = show;
    host.sending = &sending;
    fake.steps = returns;
    fake.count = 1;

    shows = 0;
    fake.taken = 0;
    left_wparam = 0x4321;
    left_proc = thunk;
    host_expect_u32("a 16-bit procedure answers",
                    w16_proc_call(&host, slot_of(thunk), 0x00030286, 0x0402, 0x1234, 7),
                    0x22221111);
    host_expect("the hook saw it first", shows == 1 && shown_proc == thunk &&
                                             shown.hwnd == 0x0286 && shown.message == 0x0402 &&
                                             shown.wparam == 0x1234 && shown.lparam == 7);
    host_expect_u32("the procedure has what it left", seen_words[4], 0x4321);

    host.loop_message = (W16Message) {0x00030286, 0x0402, 0x1234, 7};
    host.dispatching = true;
    fake.taken = 0;
    (void) w16_proc_call(&host, slot_of(thunk), 0x00030286, 0x0402, 0x1234, 8);
    host_expect_u32("another than a loop has taken is shown", shows, 2);
    fake.taken = 0;
    (void) w16_proc_call(&host, slot_of(thunk), 0x00030286, 0x0402, 0x1234, 7);
    host_expect("the one it dispatches is not", shows == 2 && fake.taken == 1);
    fake.taken = 0;
    (void) w16_proc_call(&host, slot_of(thunk), 0x00030286, 0x0402, 0x1234, 7);
    host_expect_u32("the same sent afterwards is", shows, 3);

    calls = 0;
    fake.taken = 0;
    left_proc = control;
    host_expect_u32("a control's answers for itself",
                    w16_proc_call(&host, slot_of(control), 0x00030286, 0x0402, 0x1234, 7),
                    0x5555AAAA);
    host_expect("with what the hook left", calls == 1 && call_args[0] == 0x77770000 &&
                                               call_args[1] == 0x00030286 &&
                                               call_args[3] == 0x4321);
    left_wparam = 0;
    (void) w16_proc_call(&host, slot_of(control), 0x00030286, 0x0402, 0x00051234, 7);
    host_expect("or as it was sent", calls == 2 && call_args[3] == 0x00051234);
    (void) w16_proc_call(&host, slot_of(control), 0x00030286, 0x0401, 1, 2);
    host_expect("16-bit code did not have what it sends", calls == 3 && !sending.taken);
    host_expect_u32("none was called", fake.taken, 0);

    left_proc = thunk;
    (void) w16_proc_call(&host, slot_of(control), 0x00030286, 0x0401, 1, 2);
    host_expect("a procedure put before the control's has it", fake.taken == 1 && calls == 3);
    host_expect("which its sender hears of", sending.taken);

    fake.taken = 0;
    left_proc = 0;
    host_expect_u32("nobody answers for a window that is gone",
                    w16_proc_call(&host, slot_of(control), 0x00030286, 0x0402, 0, 0), 0);
    host_expect("nobody was asked", calls == 3 && fake.taken == 0);

    shows = 0;
    (void) w16_proc_call(&host, slot_of(w16_proc32(&host, 0x00170200, W16ProcDialog)), 0x00030286,
                         0x0402, 0, 0);
    host_expect("a dialog's procedure is asked alone", shows == 0 && fake.taken == 1);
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
    test_fault_told();
    test_thunks();
    test_call();
    test_shown_thunk();
    test_hooked();
    test_thunk_entry();
}
