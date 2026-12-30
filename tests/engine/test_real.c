/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Real-mode code under an engine, as a host's step gives it back. The first
 * three parts are the cases of the test programs that hold the kernel's own
 * monitor to it, tests/fixtures/app_vm86_run.c, app_vm86_flags.c and
 * app_vm86_stopped.c, with the same code at 0700:0000. A clock of ours goes on
 * by a millisecond each time it is looked at. Then what only an engine has to
 * be told, memory that is closed and opened again, and stacks that end.
 */
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "emulated.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"
#include "real.h"
#include "vmhost_fake.h"

#define CODE_SEGMENT 0x0700U
#define CODE_LINEAR 0x7000U
#define STACK_TOP 0x0F00U
#define FLAG_LINEAR 0x7100U
#define PAGE_FAULT 14U
#define GENERAL_PROTECTION 13U
#define DEBUG_EXCEPTION 1U
#define FLAG_IOPL 0x3000U
#define FLAG_VIRTUAL_8086 0x20000U
#define NOT_LOOKED 0xFFFFFFFFU

static VmhostFake fake;
static Emulated emulated;
static Vm vm;
static GuestRegs regs;
static CpuEvent event;
static uint32_t now;

static uint32_t clock_looked(void)
{
    return now++;
}

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    VmhostFake *memory = context;

    if (linear >= CPU_MEMORY_SIZE) {
        return EnginePageNone;
    }
    *place_out = &memory->memory[linear];

    return EnginePageWrite;
}

/* @p code at 0700:@p at, and the guest there with @p eflags. */
static void begin(const uint8_t *code, uint32_t size, uint32_t at, uint32_t eflags)
{
    memcpy(&fake.memory[CODE_LINEAR + at], code, size);
    regs = (GuestRegs) {.esp = STACK_TOP,
                        .eip = at,
                        .eflags = eflags,
                        .cs = CODE_SEGMENT,
                        .ss = CODE_SEGMENT,
                        .ds = CODE_SEGMENT};
}

static cpu_step_t step(void)
{
    event = (CpuEvent) {NOT_LOOKED, NOT_LOOKED, NOT_LOOKED};

    return vm.backend->step(&vm, &regs, &event);
}

/* A step with time enough for whatever ends by itself. */
static cpu_step_t timed_step(void)
{
    vm.timed = true;
    vm.until = now + 100U;

    cpu_step_t ended = step();

    vm.timed = false;

    return ended;
}

static uint32_t ax(void)
{
    return regs.eax & 0xFFFFU;
}

static void test_events(void)
{
    static const uint8_t program[] = {
        0xB8, 0x34, 0x12, /* mov ax, 1234h */
        0xCD, 0x21,       /* int 21h */
        0xCD, 0x30,       /* int 30h */
        0xE6, 0x80,       /* out 80h, al */
        0xBA, 0xF8, 0x03, /* mov dx, 3F8h */
        0xEC,             /* in al, dx */
        0xF4,             /* hlt */
    };
    static const uint8_t faulting[] = {0xB8, 0xFF, 0xFF, 0x8E, 0xD8, 0xA0, 0x10, 0x00};
    static const uint8_t breaking[] = {0xCC, 0xB0, 0x7F, 0x04, 0x01, 0xCE, 0xF4};

    begin(program, sizeof(program), 0, 0);
    regs.ebx = 0xBEEFU;
    regs.esi = 0x5151U;
    regs.ebp = 0x4242U;
    host_expect("INT 21h", step() == CpuStepInterrupt && event.vector == 0x21);
    host_expect("past it", regs.eip == 5 && ax() == 0x1234U);
    host_expect("the registers as they were", regs.ebx == 0xBEEFU && regs.esi == 0x5151U &&
                                                  regs.ebp == 0x4242U && regs.cs == CODE_SEGMENT &&
                                                  regs.ds == CODE_SEGMENT && regs.esp == STACK_TOP);
    host_expect("INT 30h", step() == CpuStepInterrupt && event.vector == 0x30 && regs.eip == 7);
    host_expect("OUT 80h", step() == CpuStepPort && event.address == 0x80 && regs.eip == 7);
    regs.eip = 9;
    host_expect("IN from DX", step() == CpuStepPort && event.address == 0x3F8 && regs.eip == 12);
    regs.eip = 13;
    host_expect("HLT", step() == CpuStepHalt && regs.eip == 14);

    /* mov ax, 0FFFFh; mov ds, ax; mov al, [10h] */
    begin(faulting, sizeof(faulting), 0x20, 0);
    host_expect("a read past the megabyte", step() == CpuStepFault && event.vector == PAGE_FAULT);
    host_expect("where it was", event.address == 0x100000U && regs.eip == 0x25);
    host_expect("with the DS it had loaded", regs.ds == 0xFFFFU);

    /* int 3; mov al, 7Fh; add al, 1; into; hlt */
    begin(breaking, sizeof(breaking), 0x60, 0);
    host_expect("INT 3", step() == CpuStepInterrupt && event.vector == 3 && regs.eip == 0x61);
    host_expect("INTO", step() == CpuStepInterrupt && event.vector == 4 && regs.eip == 0x66);
    host_expect("and on to the HLT", step() == CpuStepHalt && regs.eip == 0x67);
}

static void test_flags(void)
{
    static const uint8_t code[] = {
        0xFA, 0x9C, 0x58,             /* cli; pushf; pop ax */
        0xFB, 0x9C, 0x5B,             /* sti; pushf; pop bx */
        0x6A, 0x00, 0x9D,             /* push 0; popf */
        0x66, 0x9C, 0x66, 0x5A,       /* pushfd; pop edx */
        0x9C, 0x0E, 0x68, 0x14, 0x00, /* pushf; push cs; push 14h */
        0xCF, 0xF4, 0xF4,             /* iret; hlt; hlt */
    };
    static const uint8_t given[] = {0x9C, 0x58, 0xF4}; /* pushf; pop ax; hlt */
    static const uint8_t spin[] = {
        0xFA,                         /* cli */
        0x80, 0x3E, 0x00, 0x01, 0x00, /* cmp byte [100h], 0 */
        0x74, 0xF9,                   /* je back to it */
        0xFB, 0xF4,                   /* sti; hlt */
    };

    begin(code, sizeof(code), 0, CPU_FLAG_INTERRUPT | CPU_FLAG_CARRY);
    host_expect("to the HLT of the IRET", step() == CpuStepHalt && regs.eip == 0x15);
    host_expect("the stack as it was", regs.cs == CODE_SEGMENT && regs.esp == STACK_TOP);
    host_expect_u32("PUSHF after CLI", ax() & (CPU_FLAG_INTERRUPT | FLAG_IOPL), FLAG_IOPL);
    host_expect_u32("PUSHF after STI", regs.ebx & (CPU_FLAG_INTERRUPT | FLAG_IOPL),
                    CPU_FLAG_INTERRUPT | FLAG_IOPL);
    host_expect_u32("PUSHFD after a POPF of 0", regs.edx, FLAG_IOPL | 2U);
    host_expect("the interrupts the host gets are the guest's",
                (regs.eflags & CPU_FLAG_INTERRUPT) == 0);

    begin(spin, sizeof(spin), 0x40, CPU_FLAG_INTERRUPT);
    vm.timed = true;
    vm.until = now + 3U;
    host_expect("a loop with the interrupts off", step() == CpuStepStopped);
    host_expect("is stopped at its deadline",
                event.vector == CPU_STOPPED_DEADLINE && (regs.eflags & CPU_FLAG_INTERRUPT) == 0);
    vm.timed = false;
    fake.memory[FLAG_LINEAR] = 1;
    host_expect("and ends when its host says so", step() == CpuStepHalt && regs.eip == 0x4A &&
                                                      (regs.eflags & CPU_FLAG_INTERRUPT) != 0);

    begin(given, sizeof(given), 0x30, CPU_FLAG_INTERRUPT);
    host_expect("interrupts on, as given", step() == CpuStepHalt && (ax() & CPU_FLAG_INTERRUPT));
    begin(given, sizeof(given), 0x30, 0);
    host_expect("interrupts off, as given", step() == CpuStepHalt && !(ax() & CPU_FLAG_INTERRUPT));

    begin(given, sizeof(given), 0x30, CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);
    host_expect("one instruction for the host, the PUSHF not counted",
                step() == CpuStepFault && event.vector == DEBUG_EXCEPTION && regs.eip == 0x32);
    host_expect("which the guest never sees",
                (ax() & (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP)) == CPU_FLAG_INTERRUPT);
    host_expect("nor the host again",
                (regs.eflags & (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP)) == CPU_FLAG_INTERRUPT);
    host_expect("and on", step() == CpuStepHalt && regs.eip == 0x33);
}

static const uint8_t spin_code[] = {0xEB, 0xFE};                         /* jmp to itself */
static const uint8_t inc_code[] = {0x40, 0xF4};                          /* inc ax; hlt */
static const uint8_t sti_code[] = {0xFA, 0xFB, 0x40, 0xF4};              /* cli; sti; inc ax; hlt */
static const uint8_t sti_cli_code[] = {0xFB, 0xFA, 0xF4};                /* sti; cli; hlt */
static const uint8_t sti_cli_inc_code[] = {0xFB, 0xFA, 0x40, 0xF4};      /* sti; cli; inc ax; hlt */
static const uint8_t sti_int_code[] = {0xFB, 0xCD, 0x21};                /* sti; int 21h */
static const uint8_t sti_pushf_code[] = {0xFB, 0x9C, 0xF4};              /* sti; pushf; hlt */
static const uint8_t sti_sti_code[] = {0xFB, 0xFB, 0xF4};                /* sti; sti; hlt */
static const uint8_t popf_code[] = {0x68, 0x02, 0x02, 0x9D, 0x40, 0xF4}; /* push 202h; popf; .. */
static const uint8_t pushfd_code[] = {0x66, 0x9C, 0x66, 0x5A, 0xF4};     /* pushfd; pop edx; hlt */
static const uint8_t nested_code[] = {0x68, 0x00, 0x70, 0x9D, 0x9C, 0x58, 0xF4};

static void test_deadline(void)
{
    uint32_t first;

    begin(spin_code, sizeof(spin_code), 0, CPU_FLAG_INTERRUPT);
    regs.ebx = 0x11111111U;
    regs.esi = 0x22222222U;
    regs.edi = 0x33333333U;
    regs.ebp = 0x44444444U;
    first = now;
    vm.timed = true;
    vm.until = now + 5U;
    host_expect("a loop is stopped", step() == CpuStepStopped);
    host_expect_u32("by its deadline", event.vector, CPU_STOPPED_DEADLINE);
    host_expect_u32("at it and no later", now - 1U - first, 5);
    host_expect("in the loop, all as it was",
                regs.eip == 0 && regs.cs == CODE_SEGMENT && regs.ebx == 0x11111111U &&
                    regs.esi == 0x22222222U && regs.edi == 0x33333333U && regs.ebp == 0x44444444U &&
                    (regs.eflags & CPU_FLAG_INTERRUPT) != 0);

    begin(inc_code, sizeof(inc_code), 0x48, CPU_FLAG_INTERRUPT);
    vm.until = now;
    host_expect("a deadline that has come already",
                step() == CpuStepStopped && event.vector == CPU_STOPPED_DEADLINE);
    host_expect("nothing has run", regs.eip == 0x48 && ax() == 0);

    /* The clock's numbers begin again from 0 after 49 days. */
    now = 0xFFFFFFFEU;
    begin(inc_code, sizeof(inc_code), 0x48, 0);
    vm.until = 5;
    host_expect("a deadline past the clock's end", step() == CpuStepHalt && ax() == 1);
    now = 7;
    begin(inc_code, sizeof(inc_code), 0x48, 0);
    vm.until = 0xFFFFFFFEU;
    host_expect("and one before its beginning", step() == CpuStepStopped && ax() == 0);
    vm.timed = false;
}

/* What ends the step at @p eip, with the interrupts the guest has then. */
static void expect_window(const char *what, const uint8_t *code, uint32_t size, cpu_step_t ended,
                          uint32_t eip, uint32_t interrupts)
{
    begin(code, size, 0x10, CPU_FLAG_WINDOW);
    host_expect(what, timed_step() == ended);
    host_expect(what, ended != CpuStepStopped || event.vector == CPU_STOPPED_WINDOW);
    host_expect_u32(what, regs.eip, 0x10U + eip);
    host_expect_u32("with the interrupts", regs.eflags & CPU_FLAG_INTERRUPT, interrupts);
    host_expect("the window and the trap are not in the flags",
                (regs.eflags & (CPU_FLAG_WINDOW | CPU_FLAG_TRAP)) == 0);
    host_expect("and nothing is left pending", !vm.shadow);
}

static void test_window(void)
{
    static const uint8_t iret_code[] = {
        0x68, 0x02, 0x02,       /* push 202h */
        0x0E, 0x68, 0x3A, 0x00, /* push cs; push 3Ah */
        0xCF, 0xF4, 0xF4,       /* iret; hlt; hlt */
        0x40, 0xF4,             /* 3A: inc ax; hlt */
    };

    expect_window("STI, one instruction later", sti_code, sizeof(sti_code), CpuStepStopped, 3,
                  CPU_FLAG_INTERRUPT);
    host_expect("that has run", ax() == 1);
    expect_window("POPF, at once", popf_code, sizeof(popf_code), CpuStepStopped, 4,
                  CPU_FLAG_INTERRUPT);
    host_expect("and nothing after it", ax() == 0 && regs.esp == STACK_TOP);
    expect_window("STI, then CLI", sti_cli_code, sizeof(sti_cli_code), CpuStepHalt, 3, 0);
    expect_window("STI, then CLI, and no trap after it", sti_cli_inc_code, sizeof(sti_cli_inc_code),
                  CpuStepHalt, 4, 0);
    host_expect("the next has run", ax() == 1);
    expect_window("STI, then INT", sti_int_code, sizeof(sti_int_code), CpuStepInterrupt, 3,
                  CPU_FLAG_INTERRUPT);
    expect_window("STI, then PUSHF", sti_pushf_code, sizeof(sti_pushf_code), CpuStepStopped, 2,
                  CPU_FLAG_INTERRUPT);
    expect_window("STI, then STI", sti_sti_code, sizeof(sti_sti_code), CpuStepStopped, 2,
                  CPU_FLAG_INTERRUPT);

    begin(iret_code, sizeof(iret_code), 0x30, CPU_FLAG_WINDOW);
    host_expect("IRET, at once", timed_step() == CpuStepStopped);
    host_expect("where it goes", event.vector == CPU_STOPPED_WINDOW && regs.eip == 0x3A &&
                                     ax() == 0 && regs.esp == STACK_TOP);

    begin(sti_code, sizeof(sti_code), 0x10, CPU_FLAG_WINDOW);
    vm.timed = true;
    vm.until = now + 2U;
    host_expect("a deadline waits for the instruction after STI",
                step() == CpuStepStopped && event.vector == CPU_STOPPED_WINDOW && ax() == 1);
    vm.timed = false;

    begin(inc_code, sizeof(inc_code), 0x48, CPU_FLAG_INTERRUPT | CPU_FLAG_WINDOW);
    host_expect("interrupts on already", timed_step() == CpuStepHalt && ax() == 1);
    begin(sti_code, sizeof(sti_code), 0x10, CPU_FLAG_WINDOW);
    host_expect("an untimed step has no window", step() == CpuStepHalt && ax() == 1);

    begin(pushfd_code, sizeof(pushfd_code), 0x50, CPU_FLAG_INTERRUPT | CPU_FLAG_WINDOW);
    host_expect("the window is not the guest's to see",
                timed_step() == CpuStepHalt &&
                    (regs.edx & (CPU_FLAG_WINDOW | FLAG_VIRTUAL_8086)) == 0);
    /* push 7000h; popf; pushf; pop ax; hlt */
    begin(nested_code, sizeof(nested_code), 0x58, CPU_FLAG_INTERRUPT);
    host_expect("NT is kept, and IOPL reads 3", step() == CpuStepHalt && ax() == 0x7002U);
}

/* IP and SP have 16 bits, whatever a host left above them. */
static void test_halves(void)
{
    static const uint8_t code[] = {0x50, 0xF4}; /* push ax; hlt */

    begin(code, sizeof(code), 0x30, 0);
    regs.eip |= 0x00050000U;
    regs.esp |= 0x00070000U;
    host_expect("a host's upper halves", step() == CpuStepHalt);
    host_expect("are cut off", regs.eip == 0x32 && regs.esp == STACK_TOP - 2U);
}

/* A refusal that names a selector is of what an instruction could not reach, and stays a fault. */
static void test_named_refusal(void)
{
    static const uint8_t code[] = {0xF4};
    cpu_step_t ended = CpuStepFault;

    begin(code, sizeof(code), 0, 0);
    event = (CpuEvent) {GENERAL_PROTECTION, 0x48, 0};
    host_expect("a fault with an error code of another's",
                real_ended(&vm, &regs, &event, false, &ended) && ended == CpuStepFault &&
                    event.vector == GENERAL_PROTECTION && regs.eip == 0);
}

/* A stack that ends with the megabyte is the instruction's own fault, and changes nothing. */
static void test_stack_ends(void)
{
    static const uint8_t pushfd[] = {0x66, 0x9C};
    static const uint8_t iret[] = {0xCF};
    static const uint8_t iretd[] = {0x66, 0xCF};

    begin(pushfd, sizeof(pushfd), 0, 0);
    regs.ss = 0xFFFFU;
    regs.esp = 0x12;
    host_expect("PUSHFD half past the end", step() == CpuStepFault);
    host_expect("is refused as it was",
                event.vector == GENERAL_PROTECTION && regs.eip == 0 && regs.esp == 0x12);
    begin(iret, sizeof(iret), 0, CPU_FLAG_INTERRUPT);
    regs.ss = 0xFFFFU;
    regs.esp = 0x0E;
    host_expect("IRET with its IP alone", step() == CpuStepFault);
    host_expect("goes nowhere", regs.eip == 0 && regs.cs == CODE_SEGMENT && regs.esp == 0x0E &&
                                    (regs.eflags & CPU_FLAG_INTERRUPT) != 0);

    begin(iretd, sizeof(iretd), 0, 0);
    memcpy(&fake.memory[CODE_LINEAR + STACK_TOP], "\x10\x00\x00\x00\x00\x07\x00\x00\x01\x02\x00",
           12);
    fake.memory[CODE_LINEAR + 0x10] = 0xF4;
    host_expect("IRETD takes three doublewords",
                step() == CpuStepHalt && regs.eip == 0x11 && regs.esp == STACK_TOP + 12U);
    host_expect("the flags with them", (regs.eflags & (CPU_FLAG_INTERRUPT | CPU_FLAG_CARRY)) ==
                                           (CPU_FLAG_INTERRUPT | CPU_FLAG_CARRY));
}

static uint8_t closed_read(void *context, uint32_t at)
{
    (void) context;
    (void) at;

    return 0;
}

static void closed_write(void *context, uint32_t at, uint8_t value)
{
    (void) context;
    (void) at;
    (void) value;
}

static void test_closed(void)
{
    static const CpuClosed closed = {0xA0000U, 0x10000U, closed_read, closed_write};
    static const uint8_t code[] = {
        0xB8, 0x00, 0xA0, 0x8E, 0xC0, /* mov ax, 0A000h; mov es, ax */
        0x26, 0xA2, 0x34, 0xFF,       /* mov es:[0FF34h], al */
        0xF4,
    };

    begin(code, sizeof(code), 0, 0);
    host_expect("open, it is memory", step() == CpuStepHalt && fake.memory[0xAFF34U] == 0);
    regs.eip = 5;
    regs.eax = 0x77;
    vm.closed = &closed;
    emulated_changed(&vm, closed.linear, closed.size);
    host_expect("closed, a write is a fault", step() == CpuStepFault);
    host_expect("of a page that is not there", event.vector == PAGE_FAULT && event.error == 6 &&
                                                   event.address == 0xAFF34U && regs.eip == 5);
    vm.closed = NULL;
    emulated_changed(&vm, closed.linear, closed.size);
    host_expect("open again, it is done", step() == CpuStepHalt);
    host_expect_u32("in the memory that was there", fake.memory[0xAFF34U], 0x77);
}

void test_engine_real(void)
{
    const EngineHost host = {.base = (uint8_t *) &fake, .page = page, .context = &fake};

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("a processor for the VM",
                emulated_start(&vm, &emulated, &tiny386_engine, &host, clock_looked));
    test_events();
    test_flags();
    test_deadline();
    test_window();
    test_halves();
    test_named_refusal();
    test_stack_ends();
    test_closed();
    emulated_end(&vm);
    host_expect("the backend it had is back",
                vm.backend->step(&vm, &regs, &event) == CpuStepNotRun);
}
