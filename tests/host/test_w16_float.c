/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WIN87EM's errors over a coprocessor of the test's own, which the library's
 * 16-bit routines are played on: how a wait tells one to the program's handler,
 * what the library's calls do to one before that, and where the program goes on
 * after one that the processor raised, which QEMU's processor never does while
 * the kernel leaves NE clear.
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_handlers.h"
#include "w16_host.h"

#define ROUTINES 32U
#define ROUTINE_BYTES 11U
#define STACK_TOP 0x0800U
#define HANDLER 0x00270042U

#define ZERO_DIVIDE 0x04U
#define OVERFLOW 0x08U
#define INVALID 0x01U

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static Vm vm;
static uint16_t code;

/* The coprocessor: its words, where its last instruction is, and how many routines ran on it. */
static struct
{
    uint16_t control;
    uint16_t status;
    uint16_t cs;
    uint16_t ip;
    uint32_t runs;
} coprocessor;

/* One of the library's routines, known by its bytes, done as the coprocessor would do it. */
static void play(Vm *machine, GuestRegs *regs)
{
    uint8_t bytes[ROUTINE_BYTES];

    coprocessor.runs++;
    if (!cpu_read(machine, regs->cs, regs->eip, bytes, sizeof(bytes))) {
        host_expect("a routine's code", false);
        return;
    }
    if (bytes[0] == 0xDB && bytes[1] == 0xE3) {
        coprocessor.control = (uint16_t) regs->eax;
        coprocessor.status = 0;
    } else if (bytes[0] == 0xDB && bytes[1] == 0xE2) {
        coprocessor.status &= 0x7F00U;
    } else if (bytes[3] == 0x50) {
        coprocessor.control = (uint16_t) regs->eax;
    } else if (bytes[9] == 0xD9) {
        regs->edx = coprocessor.status;
        regs->ecx = 0xFFFFU;
    } else if (bytes[9] == 0x8B) {
        regs->eax = coprocessor.status & 0x7F7FU;
        regs->ebx = coprocessor.control;
        regs->ecx = coprocessor.cs;
        regs->edx = coprocessor.ip;
        coprocessor.control |= 0x3FU;
    } else {
        host_expect("a routine the test knows", false);
    }
    /* Its far return. */
    regs->esp += 4U;
}

static VmhostFakeStep routines[ROUTINES];

static uint16_t segment(void)
{
    uint16_t selector = 0;
    uint32_t base = 0;

    if (vm.backend->memory_reserve(&vm, 0x1000, &base) && cpu_selectors_alloc(&vm, 1, &selector)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

        (void) cpu_segments_set(&vm, selector, 1, &descriptor);
    }

    return selector;
}

/* A task that has the library, its coprocessor as new, at 0100h of its code. */
static void started(GuestRegs *regs)
{
    for (uint32_t at = 0; at < ROUTINES; at++) {
        routines[at] = (VmhostFakeStep) {CpuStepReturned, {0, 0, 0}, 0, play};
    }
    vmhost_fake_start_protected(&vm, &fake, &segments, routines, ROUTINES);
    memset(&global, 0, sizeof(global));
    memset(&host, 0, sizeof(host));
    memset(&coprocessor, 0, sizeof(coprocessor));
    w16_global_start(&global, &vm);
    host.vm = &vm;
    host.global = &global;
    host.float_wanted = true;
    vm.return_cs = 0x001F;
    memset(regs, 0, sizeof(*regs));
    regs->ss = segment();
    regs->esp = STACK_TOP;
    code = segment();
    regs->cs = code;
    regs->eip = 0x0100;
    host_expect("the library starts", w16_float_start(&host, regs));
    host_expect_u32("with every error masked", coprocessor.control, 0x133F);
    coprocessor.runs = 0;
}

static uint16_t stacked(const GuestRegs *regs, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_read16(&vm, regs->ss, (regs->esp & 0xFFFFU) + at, &value);

    return value;
}

/* A call of __FPMATH with @p number in BX; AX's answer. */
static uint16_t called(const GuestRegs *task, uint16_t number, uint16_t ax)
{
    GuestRegs regs = *task;

    regs.ebx = number;
    regs.eax = ax;
    (void) cpu_push16(&vm, &regs, task->cs);
    (void) cpu_push16(&vm, &regs, (uint16_t) task->eip);
    host_expect("a call of __FPMATH", fp16_FPMath(&host, &regs) == CpuGoOn);
    host_expect_u32("back at its caller", regs.eip, task->eip);

    return (uint16_t) regs.eax;
}

static void test_wait(void)
{
    GuestRegs regs;
    GuestRegs before;

    started(&regs);
    host.float_handler = HANDLER;
    regs.eax = 0x11112222U;
    regs.ebx = 0x3333U;
    regs.ebp = 0x55550900U;
    regs.ds = 0x0037;
    regs.eflags = 0x0246U;
    before = regs;

    host_expect("a wait with no error", w16_float_wait(&host, &regs));
    host_expect("goes on", memcmp(&regs, &before, sizeof(regs)) == 0);
    host_expect_u32("after one look at the status", coprocessor.runs, 1);

    coprocessor.status = 0x3800U | ZERO_DIVIDE | OVERFLOW;
    host_expect("a wait with two", w16_float_wait(&host, &regs));
    host_expect_u32("goes to the handler", (uint32_t) regs.cs << 16 | regs.eip, HANDLER);
    host_expect_u32("with the first one's code", regs.eax, 0x11110083U);
    host_expect_u32("BX as it was", regs.ebx, 0x3333U);
    host_expect_u32("twelve words down", regs.esp, STACK_TOP - 24U);
    host_expect_u32("BP at its frame", regs.ebp, 0x55550000U + STACK_TOP - 18U);
    host_expect_u32("DS kept in it", stacked(&regs, 4), 0x0037);
    host_expect_u32("linked to the library's", stacked(&regs, 6), STACK_TOP - 8U + 1U);
    host_expect_u32("with the program's AX", stacked(&regs, 12), 0x2222);
    host_expect_u32("linked to the program's", stacked(&regs, 16), 0x0901);
    host_expect_u32("the wait's IP", stacked(&regs, 18), 0x0100);
    host_expect_u32("CS", stacked(&regs, 20), before.cs);
    host_expect_u32("and flags", stacked(&regs, 22), 0x0246);
    host_expect_u32("the status cleared", coprocessor.status, 0x3800);

    regs = before;
    host_expect("the next wait", w16_float_wait(&host, &regs));
    host_expect("tells of neither", memcmp(&regs, &before, sizeof(regs)) == 0);
    host_expect_u32("the library's status of both", called(&before, 8, 0), 0x000C);

    host.float_control = 0x1336;
    coprocessor.status = ZERO_DIVIDE;
    host_expect("an error the program masked", w16_float_wait(&host, &regs));
    host_expect("is not told", memcmp(&regs, &before, sizeof(regs)) == 0);
    host_expect_u32("and stays in the status", coprocessor.status, ZERO_DIVIDE);

    coprocessor.status = INVALID;
    host.float_control = 0x1332;
    host.float_errors = 0;
    host_expect_u32("an invalid operation is in the library's", called(&before, 8, 0), INVALID);
    host_expect("until a wait", w16_float_wait(&host, &regs));
    host_expect("which tells nobody", memcmp(&regs, &before, sizeof(regs)) == 0);
    host_expect_u32("and no more then", called(&before, 8, 0), 0);

    host.float_handler = 0;
    coprocessor.status = ZERO_DIVIDE;
    host_expect("one that no handler takes", !w16_float_wait(&host, &regs));
    host_expect("leaves the program where it was", memcmp(&regs, &before, sizeof(regs)) == 0);
    host_expect("and is told once", w16_float_wait(&host, &regs));
}

/* An error and then a call of the library, before any wait. */
static bool told_after(uint16_t number, uint16_t ax)
{
    GuestRegs regs;

    started(&regs);
    host.float_handler = HANDLER;
    coprocessor.status = ZERO_DIVIDE;
    (void) called(&regs, number, ax);
    host_expect("the wait after it", w16_float_wait(&host, &regs));

    return regs.eip == (HANDLER & 0xFFFFU);
}

static void test_calls(void)
{
    host_expect("begin keeps an error for the wait", told_after(0, 0));
    host_expect("reset drops it", !told_after(1, 0));
    host_expect("so does end", !told_after(2, 0));
    host_expect("a word that masks it comes too late", told_after(4, 0x133F));
    host_expect("the status leaves it", told_after(8, 0));
    host_expect("clear keeps it for the wait", told_after(9, 0));
    host_expect_u32("but not in the library's status", host.float_errors, 0);
}

/* FDIV qword [bx], two NOPs, FSTP qword [bx], as the loader leaves them; or @p bytes there. */
#define FAILED_IP 0x0100U
#define NEXT_IP 0x0104U

static uint32_t goes_on(const char *bytes, uint16_t control, uint16_t status, uint16_t cs)
{
    GuestRegs regs;

    started(&regs);
    (void) cpu_write(&vm, code, FAILED_IP, bytes, 6);
    regs.eip = NEXT_IP;
    coprocessor.control = control;
    coprocessor.status = status;
    coprocessor.cs = cs == 0 ? 0 : (uint16_t) (cs == 1 ? code : cs);
    coprocessor.ip = FAILED_IP;
    host_expect("the library answers", w16_float_error(&host, &regs));
    host_expect_u32("every error masked now", coprocessor.control & 0x3FU, 0x3FU);

    return regs.eip;
}

static void test_raised(void)
{
    static const char divided[] = "\xDC\x37\x90\x90\xDD\x1F";
    static const char worked_on[] = "\xDC\x37\x8B\xDA\xDD\x1F";
    static const char stored[] = "\xDD\x1F\x90\x90\xDD\x07";
    GuestRegs regs;

    host_expect_u32("a division that has no result runs again",
                    goes_on(divided, 0x1332, ZERO_DIVIDE, 1), FAILED_IP);
    host_expect_u32("where the processor names no selector too",
                    goes_on(divided, 0x1332, ZERO_DIVIDE, 0), FAILED_IP);
    host_expect_u32("not where it names another's", goes_on(divided, 0x1332, ZERO_DIVIDE, 0x0F),
                    NEXT_IP);
    host_expect_u32("nor once the program did more", goes_on(worked_on, 0x1332, ZERO_DIVIDE, 1),
                    NEXT_IP);
    host_expect_u32("nor where only an older, masked error is there",
                    goes_on(divided, 0x1336, ZERO_DIVIDE | OVERFLOW, 1), NEXT_IP);
    host_expect_u32("a store that overflowed runs again", goes_on(stored, 0x1332, OVERFLOW, 1),
                    FAILED_IP);
    host_expect_u32("the status keeps the error", coprocessor.status, OVERFLOW);

    started(&regs);
    host.float_block = 0;
    host_expect("without the library it is no business of its", !w16_float_error(&host, &regs));
    host_expect_u32("and nothing ran", coprocessor.runs, 0);
}

void test_w16_float(void)
{
    test_wait();
    test_calls();
    test_raised();
}
