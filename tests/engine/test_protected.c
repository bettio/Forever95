/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Protected-mode code under an engine, as its host hears of it. First a DPMI
 * client's: the cases of the test program that holds the kernel's own runs to
 * them, tests/fixtures/app_vm86_protected.c, where a fault's instruction has
 * been read by then (protected.c). A selector of the machine's own is one more
 * that the guest does not have. Then a Windows program's: calls to the host's
 * entries, calls back into the guest from one, and how each level ends.
 */
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "emulated.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"
#include "segments.h"
#include "vmhost_fake.h"

#define SEGMENT_SIZE 0x1000U
#define STACK_TOP 0x0800U
#define HALT 0xF4U

#define DEBUG_EXCEPTION 1U
#define NOT_PRESENT 11U
#define STACK_FAULT 12U
#define GENERAL_PROTECTION 13U
#define PAGE_FAULT 14U
/* Carry, parity, auxiliary, zero, sign, direction, overflow and NT. */
#define FLAGS_GIVEN 0x4CD5U
#define FLAG_OVERFLOW 0x0800U
#define DESCRIPTOR_PRESENT 0x00008000U

/* A client's selectors. */
#define CODE32 CPU_SELECTOR(16)
#define CODE16 CPU_SELECTOR(17)
#define DATA CPU_SELECTOR(18)
#define STACK32 CPU_SELECTOR(19)
#define STACK16 CPU_SELECTOR(20)
#define FLAT CPU_SELECTOR(21)
#define ABSENT_CODE CPU_SELECTOR(22)
#define ABSENT_DATA CPU_SELECTOR(23)
#define EMPTY CPU_SELECTOR(24)
#define KERNEL_CODE 0x08U
#define FLAT_CODE 0x1BU

/* One guest, with what its host has for it. */
typedef struct
{
    VmhostFake fake;
    CpuSegments segments;
    Emulated emulated;
    Vm vm;
    uint32_t code;
    uint32_t data;
    uint32_t stack;
} Guest;

static Guest guests[2];
static Guest *const guest = &guests[0];
static GuestRegs regs;
static CpuEvent event;
static uint32_t now;

static uint32_t clock_looked(void)
{
    return now++;
}

/* The megabyte of a guest that has one, and what it was given past it and has not given back. */
static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    Guest *own = context;
    uint32_t past = linear - VMHOST_FAKE_ARENA_BASE;

    if (own->vm.low && linear < CPU_MEMORY_SIZE) {
        *place_out = &own->fake.memory[linear];
        return EnginePageWrite;
    }
    if (past >= own->fake.reserved ||
        (own->fake.released != 0 && linear == own->fake.released_at) ||
        (own->fake.shrunk_at != 0 && linear == own->fake.shrunk_at + own->fake.shrunk_to)) {
        return EnginePageNone;
    }
    *place_out = &own->fake.arena[past];

    return EnginePageWrite;
}

static bool memory_make(Guest *own, uint32_t *linear_out)
{
    return cpu_memory_take(&own->vm, SEGMENT_SIZE, linear_out);
}

static void guest_make(Guest *own, bool low)
{
    const EngineHost host = {.base = (uint8_t *) &own->fake, .page = page, .context = own};

    vmhost_fake_start_protected(&own->vm, &own->fake, &own->segments, NULL, 0);
    own->vm.low = low;
    host_expect("a processor",
                emulated_start(&own->vm, &own->emulated, &tiny386_engine, &host, clock_looked));
    host_expect("a guest's memory", memory_make(own, &own->code) && memory_make(own, &own->data) &&
                                        memory_make(own, &own->stack));
}

static void segment_make(Guest *own, uint16_t selector, uint32_t base, uint32_t limit,
                         cpu_segment_t kind, bool present)
{
    CpuDescriptor descriptor = cpu_descriptor(base, limit, kind);

    descriptor.high &= present ? 0xFFFFFFFFU : ~DESCRIPTOR_PRESENT;
    host_expect("a segment of the guest's",
                cpu_selectors_take(&own->vm, selector, 1) &&
                    cpu_segments_set(&own->vm, selector, 1, &descriptor));
}

static void client_make(Guest *own)
{
    const uint32_t end = SEGMENT_SIZE - 1U;

    guest_make(own, true);
    segment_make(own, CODE32, own->code, end, CpuSegmentCode32, true);
    segment_make(own, CODE16, own->code, end, CpuSegmentCode16, true);
    segment_make(own, DATA, own->data, end, CpuSegmentData32, true);
    segment_make(own, STACK32, own->stack, end, CpuSegmentData32, true);
    segment_make(own, STACK16, own->stack, end, CpuSegmentData16, true);
    segment_make(own, FLAT, 0, 0xFFFFFFFFU, CpuSegmentData32, true);
    segment_make(own, ABSENT_CODE, own->code, end, CpuSegmentCode32, false);
    segment_make(own, ABSENT_DATA, own->data, end, CpuSegmentData32, false);
}

static uint8_t *host_at(Guest *own, uint32_t linear)
{
    return &own->fake.arena[linear - VMHOST_FAKE_ARENA_BASE];
}

/* @p code at the start of the guest's code, HLTs behind it, and the guest there. */
static void place(Guest *own, const uint8_t *code, uint32_t size)
{
    memset(host_at(own, own->code), HALT, SEGMENT_SIZE);
    memcpy(host_at(own, own->code), code, size);
}

static void begin(const uint8_t *code, uint32_t size, uint16_t cs, uint32_t eflags)
{
    place(guest, code, size);
    regs = (GuestRegs) {.esp = STACK_TOP, .eflags = eflags, .cs = cs, .ss = STACK32, .ds = DATA};
    if (cs == CODE16) {
        regs.ss = STACK16;
    }
}

static cpu_step_t step(void)
{
    event = (CpuEvent) {0xFFFFU, 0xFFFFU, 0xFFFFU};

    return guest->vm.backend->step(&guest->vm, &regs, &event);
}

static bool faulted(uint32_t vector, uint32_t error, uint32_t eip)
{
    return step() == CpuStepFault && event.vector == vector && event.error == error &&
           regs.eip == eip;
}

static void test_client_registers(void)
{
    static const uint8_t int31[] = {0xCD, 0x31};
    GuestRegs given;

    begin(int31, sizeof(int31), CODE32, FLAGS_GIVEN);
    regs.eax = 0x11111111U;
    regs.ebx = 0x22222222U;
    regs.ecx = 0x33333333U;
    regs.edx = 0x44444444U;
    regs.esi = 0x55555555U;
    regs.edi = 0x66666666U;
    regs.ebp = 0x77777777U;
    regs.es = STACK16;
    regs.fs = FLAT;
    regs.gs = CODE16;
    given = regs;
    given.eip = 2;
    host_expect("INT 31h", step() == CpuStepInterrupt && event.vector == 0x31);
    host_expect("every register as it was, past it", memcmp(&regs, &given, sizeof(regs)) == 0);

    begin(int31, sizeof(int31), CODE32, 0);
    regs.ds = EMPTY;
    regs.es = ABSENT_DATA;
    regs.fs = KERNEL_CODE;
    regs.gs = DATA;
    host_expect("INT 31h with segments that are gone", step() == CpuStepInterrupt);
    host_expect("which are null now", regs.ds == 0 && regs.es == 0 && regs.fs == 0);
    host_expect("and not the one that is there", regs.gs == DATA);
}

static void test_client_events(void)
{
    static const struct
    {
        const char *what;
        uint8_t code[2];
        cpu_step_t ended;
        /* The event's vector, or for a port its address. */
        uint32_t which;
        uint32_t eip;
    } events[] = {
        {"INT 21h", {0xCD, 0x21}, CpuStepInterrupt, 0x21, 2},
        {"INT 30h, no call of the kernel's", {0xCD, 0x30}, CpuStepInterrupt, 0x30, 2},
        {"INT 3", {0xCC}, CpuStepInterrupt, 3, 1},
        {"INTO", {0xCE}, CpuStepInterrupt, 4, 1},
        {"HLT", {HALT}, CpuStepHalt, GENERAL_PROTECTION, 1},
        {"IN from 60h", {0xE4, 0x60}, CpuStepPort, 0x60, 0},
        {"OUT to DX", {0xEE}, CpuStepPort, 0x3C9, 0},
    };
    static const uint8_t cli[] = {0xFA, HALT};
    static const uint8_t sti[] = {0xFB, HALT};
    static const uint8_t popf[] = {0x52, 0x9D, HALT};                      /* push edx; popf; hlt */
    static const uint8_t control[] = {0x0F, 0x20, 0xC0, 0x0F, 0x06, HALT}; /* mov eax, cr0; clts */
    static const uint16_t widths[] = {CODE32, CODE16};

    for (size_t width = 0; width < 2; width++) {
        for (size_t at = 0; at < sizeof(events) / sizeof(events[0]); at++) {
            begin(events[at].code, sizeof(events[at].code), widths[width], FLAG_OVERFLOW);
            regs.edx = 0x3C9;
            host_expect(events[at].what, step() == events[at].ended);
            host_expect_u32(events[at].what,
                            events[at].ended == CpuStepPort ? event.address : event.vector,
                            events[at].which);
            host_expect_u32("where it goes on", regs.eip, events[at].eip);
        }
    }

    begin(cli, sizeof(cli), CODE32, CPU_FLAG_INTERRUPT);
    host_expect("CLI is done", step() == CpuStepHalt && (regs.eflags & CPU_FLAG_INTERRUPT) == 0);
    begin(sti, sizeof(sti), CODE32, 0);
    host_expect("STI is done", step() == CpuStepHalt && (regs.eflags & CPU_FLAG_INTERRUPT) != 0);
    begin(popf, sizeof(popf), CODE32, CPU_FLAG_INTERRUPT);
    host_expect("POPF changes no interrupt flag",
                step() == CpuStepHalt && (regs.eflags & CPU_FLAG_INTERRUPT) != 0);
    host_expect("and takes the rest", (regs.eflags & FLAGS_GIVEN) == 0 && regs.esp == STACK_TOP);
    begin(control, sizeof(control), CODE32, 0);
    regs.eax = 0x1234;
    host_expect("a control register is passed over", step() == CpuStepHalt && regs.eip == 6);
    host_expect("and says nothing", regs.eax == 0x1234);
}

static void test_client_faults(void)
{
    static const uint8_t page_read[] = {0xA1, 0x00, 0x00, 0x20, 0x00}; /* mov eax, [200000h] */
    static const uint8_t load[] = {0x8E, 0xC3};                        /* mov es, bx */
    static const uint8_t flat[] = {0xEA, 0x00, 0x00, 0x00, 0x00, FLAT_CODE, 0x00};
    static const uint8_t nop[] = {0x90};
    static const struct
    {
        const char *what;
        uint16_t cs;
        uint16_t ss;
        uint32_t eip;
        uint32_t vector;
        uint32_t error;
    } refused[] = {
        {"no CS", 0, STACK32, 0, GENERAL_PROTECTION, 0},
        {"the kernel's CS", KERNEL_CODE, STACK32, 0, GENERAL_PROTECTION, KERNEL_CODE},
        {"data for CS", DATA, STACK32, 0, GENERAL_PROTECTION, DATA & ~3U},
        {"an empty CS", EMPTY, STACK32, 0, GENERAL_PROTECTION, EMPTY & ~3U},
        {"EIP past CS's end", CODE32, STACK32, SEGMENT_SIZE, GENERAL_PROTECTION, 0},
        {"no SS", CODE32, 0, 0, GENERAL_PROTECTION, 0},
        {"code for SS", CODE32, CODE32, 0, GENERAL_PROTECTION, CODE32 & ~3U},
        {"an empty SS", CODE32, EMPTY, 0, GENERAL_PROTECTION, EMPTY & ~3U},
        {"a CS that is not present", ABSENT_CODE, STACK32, 0, NOT_PRESENT, ABSENT_CODE & ~3U},
        {"an SS that is not present", CODE32, ABSENT_DATA, 0, STACK_FAULT, ABSENT_DATA & ~3U},
    };

    begin(page_read, sizeof(page_read), CODE32, 0);
    regs.ds = FLAT;
    host_expect("memory the guest was not given", faulted(PAGE_FAULT, 4, 0));
    host_expect_u32("named by its address", event.address, 0x200000U);
    begin(load, sizeof(load), CODE32, 0);
    regs.ebx = ABSENT_DATA;
    host_expect("a segment that is not present", faulted(NOT_PRESENT, ABSENT_DATA & ~3U, 0));
    begin(flat, sizeof(flat), CODE32, 0);
    host_expect("the machine's own code", faulted(GENERAL_PROTECTION, FLAT_CODE & ~3U, 0));

    for (size_t at = 0; at < sizeof(refused) / sizeof(refused[0]); at++) {
        begin(nop, sizeof(nop), CODE32, 0);
        regs.cs = refused[at].cs;
        regs.ss = refused[at].ss;
        regs.eip = refused[at].eip;
        host_expect(refused[at].what,
                    faulted(refused[at].vector, refused[at].error, refused[at].eip));
        host_expect(refused[at].what, regs.cs == refused[at].cs && regs.ss == refused[at].ss);
    }
}

static void test_client_stops(void)
{
    static const uint8_t spin[] = {0xEB, 0xFE};
    static const uint8_t sti[] = {0xFB, 0x40, 0x40, HALT}; /* sti; two inc eax; hlt */
    static const uint8_t two[] = {0x40, 0x40};

    begin(spin, sizeof(spin), CODE32, CPU_FLAG_INTERRUPT);
    regs.esi = 0x22222222U;
    guest->vm.timed = true;
    guest->vm.until = now + 3U;
    host_expect("a loop is stopped at its deadline",
                step() == CpuStepStopped && event.vector == CPU_STOPPED_DEADLINE);
    host_expect("in the loop", regs.eip == 0 && regs.esi == 0x22222222U && regs.cs == CODE32 &&
                                   (regs.eflags & CPU_FLAG_INTERRUPT) != 0);
    begin(two, sizeof(two), CODE32, 0);
    guest->vm.until = now;
    host_expect("a deadline that has come already", step() == CpuStepStopped && regs.eax == 0);

    guest->vm.until = now + 100U;
    begin(sti, sizeof(sti), CODE32, CPU_FLAG_WINDOW);
    host_expect("STI opens the window",
                step() == CpuStepStopped && event.vector == CPU_STOPPED_WINDOW);
    host_expect("one instruction later", regs.eip == 2 && regs.eax == 1);
    host_expect("with no trap left",
                (regs.eflags & (CPU_FLAG_TRAP | CPU_FLAG_WINDOW)) == 0 && !guest->vm.shadow);
    guest->vm.timed = false;

    begin(two, sizeof(two), CODE32, CPU_FLAG_TRAP);
    host_expect("one instruction at a time", faulted(DEBUG_EXCEPTION, 0, 1));
    host_expect("the trap flag is the client's", (regs.eflags & CPU_FLAG_TRAP) != 0);
}

/* A POPF for the flags of a "pushf, cli" gives the interrupts back, where the user has that. */
static void test_client_popf(void)
{
    /* pushf; cli; inc eax; popf; inc eax; hlt */
    static const uint8_t section[] = {0x9C, 0xFA, 0x40, 0x9D, 0x40, HALT};
    static const uint16_t widths[] = {CODE32, CODE16};

    for (size_t width = 0; width < 2; width++) {
        begin(section, sizeof(section), widths[width], CPU_FLAG_INTERRUPT);
        host_expect("off for good, as on Windows 95",
                    step() == CpuStepHalt && (regs.eflags & CPU_FLAG_INTERRUPT) == 0);

        guest->vm.popf_restores = true;
        begin(section, sizeof(section), widths[width], CPU_FLAG_INTERRUPT);
        host_expect("on again at the POPF", step() == CpuStepHalt);
        host_expect_u32("with no trap left", regs.eflags & (CPU_FLAG_TRAP | CPU_FLAG_INTERRUPT),
                        CPU_FLAG_INTERRUPT);
        host_expect("each instruction once", regs.eax == 2 && regs.esp == STACK_TOP);

        begin(section, sizeof(section), widths[width], CPU_FLAG_INTERRUPT | CPU_FLAG_WINDOW);
        host_expect("which opens the window",
                    step() == CpuStepStopped && event.vector == CPU_STOPPED_WINDOW);
        host_expect("right behind it", regs.eip == 4 && regs.eax == 1);
        guest->vm.popf_restores = false;
    }
}

/* What the VM gives back, or cuts short, is no memory to the guest from then on. */
static void test_client_memory(void)
{
    static const uint8_t code[] = {0xA0, 0x00, 0x00, 0x00, 0x00, HALT}; /* mov al, [0] */
    static const uint8_t past[] = {0xA0, 0x00, 0x10, 0x00, 0x00, HALT}; /* mov al, [1000h] */
    uint32_t block;

    host_expect("two pages", cpu_memory_take(&guest->vm, 2U * SEGMENT_SIZE, &block));
    segment_make(guest, CPU_SELECTOR(30), block, 2U * SEGMENT_SIZE - 1U, CpuSegmentData32, true);
    begin(past, sizeof(past), CODE32, 0);
    regs.ds = CPU_SELECTOR(30);
    host_expect("the second can be read", step() == CpuStepHalt);
    guest->vm.backend->memory_shrink(&guest->vm, block, SEGMENT_SIZE);
    regs.eip = 0;
    host_expect("and not once it is cut off", faulted(PAGE_FAULT, 4, 0));
    begin(code, sizeof(code), CODE32, 0);
    regs.ds = CPU_SELECTOR(30);
    host_expect("the first still can", step() == CpuStepHalt);
    guest->vm.backend->memory_release(&guest->vm, block);
    regs.eip = 0;
    host_expect("until it is given back", faulted(PAGE_FAULT, 4, 0));
}

/* Two guests, each waiting for a word that the other writes: neither has the other's registers. */
static void test_two_clients(void)
{
    static const uint8_t code[] = {
        0xC7, 0x43, 0x04, 0x01, 0x00, 0x00, 0x00, /* mov dword [ebx + 4], 1 */
        0x83, 0x3B, 0x00,                         /* cmp dword [ebx], 0 */
        0x74, 0xFB,                               /* je back to it */
        HALT,
    };
    GuestRegs both[2];
    uint32_t halts = 0;

    client_make(&guests[1]);
    for (uint32_t at = 0; at < 2; at++) {
        place(&guests[at], code, sizeof(code));
        both[at] = (GuestRegs) {
            .ebx = 0x100U + at, .esp = STACK_TOP, .cs = CODE32, .ss = STACK32, .ds = DATA};
        guests[at].vm.timed = true;
    }
    for (uint32_t turn = 0; turn < 8 && halts != 3; turn++) {
        uint32_t at = turn % 2U;
        Guest *own = &guests[at];

        own->vm.until = now + 2U;
        if (own->vm.backend->step(&own->vm, &both[at], &event) == CpuStepHalt) {
            halts |= 1U << at;
        }
        memcpy(host_at(&guests[1U - at], guests[1U - at].data + 0x101U - at),
               host_at(own, own->data + 0x104U + at), 1);
    }
    host_expect_u32("both have come to their HLT", halts, 3);
    host_expect("each with its own registers", both[0].ebx == 0x100U && both[1].ebx == 0x101U);
    guests[0].vm.timed = false;
    emulated_end(&guests[1].vm);
}

/* A Windows program's selectors. */
#define TASK_CODE CPU_SELECTOR(40)
#define TASK_DATA CPU_SELECTOR(41)
#define ENTRIES_FIRST 0x0100U
/* What each of the host's entries does. */
#define ENTRY_ADD (ENTRIES_FIRST + 0U)
#define ENTRY_CALL_BACK (ENTRIES_FIRST + 1U)
#define ENTRY_NOWHERE (ENTRIES_FIRST + 2U)
#define ENTRY_STOP (ENTRIES_FIRST + 3U)
#define PROCEDURE_AT 0x0100U
/* The most calls into the guest at once that a test makes. */
#define NESTING 3U

/*
 * What the host has seen of the guest, a letter each: its events and its
 * entries. A capital one has the interrupts on.
 */
static char seen[64];
static uint32_t nesting;
static cpu_run_t called_back;

static void see(char what)
{
    size_t length = strlen(seen);

    if (length + 1U < sizeof(seen)) {
        seen[length] = what;
        seen[length + 1U] = '\0';
    }
}

static bool interrupts_on(const GuestRegs *given)
{
    return (given->eflags & CPU_FLAG_INTERRUPT) != 0;
}

static cpu_next_t task_interrupt(Vm *vm, uint8_t vector, GuestRegs *given)
{
    (void) vm;
    host_expect_u32("the vector", vector, 0x21);
    see(interrupts_on(given) ? 'I' : 'i');

    return CpuGoOn;
}

static cpu_next_t task_port(Vm *vm, uint16_t port, GuestRegs *given)
{
    (void) vm;
    host_expect_u32("the port", port, 0x60);
    see(interrupts_on(given) ? 'P' : 'p');
    given->eip += 2;

    return CpuGoOn;
}

static cpu_next_t task_halt(Vm *vm, GuestRegs *given)
{
    (void) vm;
    (void) given;
    see('h');

    return CpuStop;
}

static cpu_next_t task_fault(Vm *vm, const CpuEvent *fault, GuestRegs *given)
{
    (void) vm;
    (void) given;
    event = *fault;
    see('f');

    return CpuStop;
}

/* Two words added, as a PASCAL function: the callee takes them off the stack. */
static cpu_next_t entry_add(Vm *vm, GuestRegs *given)
{
    uint16_t first;
    uint16_t second;

    host_expect("the caller's arguments",
                cpu_read16(vm, given->ss, (given->esp & 0xFFFFU) + 6U, &first) &&
                    cpu_read16(vm, given->ss, (given->esp & 0xFFFFU) + 4U, &second));
    cpu_answer(vm, &given->eax, (uint32_t) first + second);
    see(interrupts_on(given) ? 'A' : 'a');

    return cpu_far_return(vm, given, 4) ? CpuGoOn : CpuStop;
}

/* The guest's own procedure, called back with how deep it is, and its answer passed on. */
static cpu_next_t entry_call_back(Vm *vm, GuestRegs *given)
{
    GuestRegs inner = *given;
    const uint16_t words[] = {(uint16_t) ++nesting};

    see('(');
    called_back = cpu_call_far(vm, &inner, TASK_CODE, PROCEDURE_AT, words, 1);
    see(')');
    if (called_back != CpuRunReturned) {
        return CpuStop;
    }
    host_expect("the stack is where it was", (inner.esp & 0xFFFFU) == (given->esp & 0xFFFFU));
    given->eax = inner.eax;

    return cpu_far_return(vm, given, 0) ? CpuGoOn : CpuStop;
}

static cpu_next_t task_entry(Vm *vm, uint32_t index, GuestRegs *given)
{
    host_expect("an entry has no place of its own", given->cs == 0 && given->eip == 0);
    host_expect("the guest's stack is known",
                vm->stack_ss == given->ss && vm->stack_esp == given->esp);
    switch (index) {
    case ENTRY_ADD:
        return entry_add(vm, given);
    case ENTRY_CALL_BACK:
        return entry_call_back(vm, given);
    case ENTRY_NOWHERE:
        see('n');
        given->cs = TASK_DATA;
        return CpuGoOn;
    default:
        see('s');
        return CpuStop;
    }
}

static const CpuCallouts task_callouts = {task_interrupt, task_port,  task_halt,
                                          task_fault,     task_entry, NULL};

static CpuEntries entries;

/* A far call to an entry: 9A, its offset and its selector. */
static void call_entry(uint8_t *at, uint32_t index)
{
    uint32_t offset = entries.first_offset + (index - ENTRIES_FIRST) * entries.stride;

    at[0] = 0x9A;
    at[1] = (uint8_t) offset;
    at[2] = (uint8_t) (offset >> 8);
    at[3] = (uint8_t) entries.selector;
    at[4] = (uint8_t) (entries.selector >> 8);
}

static cpu_run_t task_run(const uint8_t *code, uint32_t size)
{
    place(guest, code, size);
    regs = (GuestRegs) {.eax = 0xAAAA0000U,
                        .esp = 0x12340000U | STACK_TOP,
                        .cs = TASK_CODE,
                        .ss = TASK_DATA,
                        .ds = TASK_DATA};
    seen[0] = '\0';
    nesting = 0;

    return cpu_run(&guest->vm, &regs) ? CpuRunStopped : CpuRunNotRun;
}

static void test_task_entries(void)
{
    uint8_t code[] = {
        0x6A, 0x05, 0x6A, 0x07,       /* push 5; push 7 */
        0x9A, 0x00, 0x00, 0x00, 0x00, /* 4: call the entry that adds */
        0x89, 0xC3,                   /* mov bx, ax */
        0xFA,                         /* cli */
        0x6A, 0x01, 0x6A, 0x02,       /* push 1; push 2 */
        0x9A, 0x00, 0x00, 0x00, 0x00, /* 16: call it again */
        0xCD, 0x21, 0xE4, 0x60,       /* int 21h; in al, 60h */
        0xFB, 0xCD, 0x21,             /* sti; int 21h */
        0x6A, 0x01, 0x6A, 0x02,       /* push 1; push 2 */
        0x9A, 0x00, 0x00, 0x00, 0x00, /* 32: and once more */
        HALT,
    };

    host_expect("entries where the native backend has them",
                entries.first_offset == 8 && entries.stride == 6 &&
                    entries.first_index == ENTRIES_FIRST && entries.count == 4);
    call_entry(&code[4], ENTRY_ADD);
    call_entry(&code[16], ENTRY_ADD);
    call_entry(&code[32], ENTRY_ADD);
    host_expect("a program that calls its host", task_run(code, sizeof(code)) == CpuRunStopped);
    host_expect("each in its turn, with the interrupts it has", strcmp(seen, "AaipIAh") == 0);
    host_expect_u32("the first sum", regs.ebx & 0xFFFFU, 12);
    host_expect_u32("the last, and the upper half its own", regs.eax, 0xAAAA0003U);
    host_expect_u32("the stack is even", regs.esp, 0x12340000U | STACK_TOP);
}

static void test_task_call_back(void)
{
    /* The procedure calls back in its turn until it is called for the third time. */
    static const uint8_t procedure[] = {
        0x55, 0x89,    0xE5,             /* push bp; mov bp, sp */
        0x8B, 0x46,    0x06,             /* mov ax, [bp + 6] */
        0x3D, NESTING, 0x00,             /* cmp ax, 3 */
        0x74, 0x05,                      /* je past the call */
        0x9A, 0x00,    0x00, 0x00, 0x00, /* 11: call the entry that calls back */
        0x05, 0x10,    0x00,             /* add ax, 10h */
        0x5D, 0xCA,    0x02, 0x00,       /* pop bp; retf 2 */
    };
    uint8_t code[PROCEDURE_AT + sizeof(procedure)] = {0x9A, 0, 0, 0, 0, HALT};

    memset(&code[6], HALT, sizeof(code) - 6U);
    memcpy(&code[PROCEDURE_AT], procedure, sizeof(procedure));
    call_entry(&code[0], ENTRY_CALL_BACK);
    call_entry(&code[PROCEDURE_AT + 11U], ENTRY_CALL_BACK);
    host_expect("a program that is called back", task_run(code, sizeof(code)) == CpuRunStopped);
    host_expect("one call inside another", strcmp(seen, "((()))h") == 0);
    host_expect_u32("each adds to the last one's answer", regs.eax & 0xFFFFU, NESTING + 0x30U);
    host_expect_u32("and none is left open", guest->vm.depth, 0);

    /* A HLT in the procedure stops its level, and the entry stops the one above. */
    code[PROCEDURE_AT] = HALT;
    host_expect("a level that is stopped", task_run(code, sizeof(code)) == CpuRunStopped);
    host_expect("stops alone, and its caller hears it",
                strcmp(seen, "(h)") == 0 && called_back == CpuRunStopped);
}

static void test_task_ends(void)
{
    uint8_t code[] = {0x9A, 0, 0, 0, 0, HALT};
    static const uint8_t control[] = {0x0F, 0x20, 0xC0};          /* mov eax, cr0 */
    static const uint8_t load[] = {0xB8, 0x08, 0x00, 0x8E, 0xD8}; /* mov ax, 8; mov ds, ax */
    static const uint8_t own_halt[] = {0xEB, 0x06, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, HALT};

    call_entry(code, ENTRY_STOP);
    host_expect("an entry that stops",
                task_run(code, sizeof(code)) == CpuRunStopped && strcmp(seen, "s") == 0);
    call_entry(code, ENTRY_NOWHERE);
    host_expect("one that leaves nothing to run",
                task_run(code, sizeof(code)) == CpuRunStopped && strcmp(seen, "n") == 0);
    host_expect("a control register is the program's fault",
                task_run(control, sizeof(control)) == CpuRunStopped && strcmp(seen, "f") == 0 &&
                    event.vector == GENERAL_PROTECTION && event.error == 0 && regs.eip == 0);
    host_expect("so is a selector that is none", task_run(load, sizeof(load)) == CpuRunStopped &&
                                                     strcmp(seen, "f") == 0 && regs.eip == 3);
    host_expect_u32("named by the fault", event.error, 8);
    host_expect("a HLT where a stub would be is a HLT",
                task_run(own_halt, sizeof(own_halt)) == CpuRunStopped && strcmp(seen, "h") == 0);

    call_entry(code, ENTRY_STOP);
    code[1] += 3;
    host_expect("a call into the middle of a stub is a HLT too",
                task_run(code, sizeof(code)) == CpuRunStopped && strcmp(seen, "h") == 0);

    host_expect("no block of none", !cpu_entries_make(&guest->vm, 1, 0, &entries));
    host_expect("nor of more than a segment holds",
                !cpu_entries_make(&guest->vm, 1, 10922, &entries));
}

/* An engine that does nothing but keep what it is told of its host's memory. */
static uint32_t told_from;
static uint32_t told_to;
static uint32_t tellings;

static EngineProcessor *deaf_make(const EngineHost *host)
{
    return (EngineProcessor *) (uintptr_t) host;
}

static void deaf_end(EngineProcessor *own)
{
    (void) own;
}

static engine_end_t deaf_run(EngineProcessor *own, CpuDescriptor *own_table, GuestRegs *given,
                             uint32_t instructions, CpuEvent *fault)
{
    (void) own;
    (void) own_table;
    (void) given;
    (void) instructions;
    *fault = (CpuEvent) {0, 0, 0};

    return EngineFaulted;
}

static void deaf_changed(EngineProcessor *own, uint32_t linear, uint32_t size)
{
    (void) own;
    told_from = linear;
    told_to = linear + (size - 1U);
    tellings++;
}

static const Engine deaf_engine = {
    .name = "deaf",
    .make = deaf_make,
    .end = deaf_end,
    .run = deaf_run,
    .changed = deaf_changed,
};

/* Whether the engine heard once that the page at @p linear may be another now. */
static bool was_told(uint32_t linear)
{
    bool told = tellings == 1 && told_from <= linear && told_to >= linear + SEGMENT_SIZE - 1U;

    tellings = 0;

    return told;
}

/* An engine may keep any answer about a page, "nothing" too: what the VM changes is said to it. */
static void test_told(void)
{
    const EngineHost host = {.page = page, .context = guest};
    uint32_t block;

    vmhost_fake_start(&guest->vm, &guest->fake, NULL, 0);
    host_expect("the deaf engine",
                emulated_start(&guest->vm, &guest->emulated, &deaf_engine, &host, clock_looked));
    host_expect("two pages", cpu_memory_take(&guest->vm, 2U * SEGMENT_SIZE, &block));
    host_expect("it heard of memory that is there now", was_told(block + SEGMENT_SIZE));
    guest->vm.backend->memory_shrink(&guest->vm, block, SEGMENT_SIZE);
    host_expect("of a block that is shorter", was_told(block + SEGMENT_SIZE));
    guest->vm.backend->memory_release(&guest->vm, block);
    host_expect("and of one that is gone", was_told(block));
    emulated_end(&guest->vm);
}

static void task_make(void)
{
    CpuEntries back;

    guest_make(guest, false);
    segment_make(guest, TASK_CODE, guest->code, SEGMENT_SIZE - 1U, CpuSegmentCode16, true);
    segment_make(guest, TASK_DATA, guest->data, SEGMENT_SIZE - 1U, CpuSegmentData16, true);
    guest->vm.callouts = &task_callouts;
    host_expect("the stub that calls come back to",
                cpu_entries_make(&guest->vm, CPU_ENTRY_RETURN, 1, &back));
    host_expect("the host's entries", cpu_entries_make(&guest->vm, ENTRIES_FIRST, 4, &entries));
}

void test_engine_protected(void)
{
    client_make(guest);
    test_client_registers();
    test_client_events();
    test_client_faults();
    test_client_stops();
    test_client_popf();
    test_client_memory();
    test_two_clients();
    emulated_end(&guest->vm);

    test_told();

    task_make();
    test_task_entries();
    test_task_call_back();
    test_task_ends();
    emulated_end(&guest->vm);
}
