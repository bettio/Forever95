/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pm16.h"

#include <stddef.h>

#include "decode16.h"
#include "segments.h"
#include "win32.h"

#define SYSCALL_LDT_SET 0xF026UL
#define SYSCALL_LDT_CLEAR 0xF027UL
#define SYSCALL_FLAT_STACK_FIELD 0xF028UL

#define FLAT_CODE 0x1BU
#define SELECTOR_TABLE 0x0004U
#define OFFSET_MASK 0xFFFFU

/* What a fault's record says: the codes the kernel gives (ADR-265). */
#define CODE_BREAKPOINT 0x80000003UL
#define CODE_PRIVILEGED 0xC0000096UL
#define UNWINDING 0x6UL
#define VECTOR_GENERAL_PROTECTION 13U
#define VECTOR_PAGE_FAULT 14U
#define ERROR_SOFTWARE_INTERRUPT 2U
#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define FLAGS_RESUMED 0x0202U
/*
 * The guest's memory comes in slots of 64 KiB carved from reservations of
 * 16 MiB: a task's global blocks, an installer's dozens, would each take one
 * of the process's address space regions (the kernel keeps 64 a process) if
 * each were reserved apart. Each block's pages are committed as before and no
 * further, so a write past them page faults as it did (W3's F8); each is a
 * run of committed pages, of which the kernel keeps 128 a process, so a task
 * holds about a hundred blocks at once (PROVISIONAL: Windows 95 holds
 * thousands).
 */
#define SLOT_SIZE 0x10000U
#define CHUNK_SLOTS 256U
#define CHUNKS_MOST 16U

typedef struct
{
    uint32_t base;
    /* At an allocation's first slot, how many slots it spans; 0 elsewhere. */
    uint16_t span[CHUNK_SLOTS];
    bool used[CHUNK_SLOTS];
} MemoryChunk;

/* One task a process (ADR-276), so one set of chunks. */
static MemoryChunk memory_chunks[CHUNKS_MOST];
#define FLAG_INTERRUPT 0x0200U

/* An entry block: a far jump to the relay, then each entry's push of its index and a jump back. */
#define ENTRY_HEAD 8U
#define ENTRY_STRIDE 6U

/* What the relay saves on the guest's stack: the flags, the eight registers, four segments, the
 * index. */
#define RELAY_SAVED 54U
#define SAVED_FLAGS 0U
#define SAVED_EDI 4U
#define SAVED_ESI 8U
#define SAVED_EBP 12U
#define SAVED_ESP 16U
#define SAVED_EBX 20U
#define SAVED_EDX 24U
#define SAVED_ECX 28U
#define SAVED_EAX 32U
#define SAVED_GS 36U
#define SAVED_FS 40U
#define SAVED_ES 44U
#define SAVED_DS 48U
#define SAVED_INDEX 52U

/*
 * A level: one entry into guest code, by a run or a far call. Its first two
 * words are the SEH registration FS:[0] chains while its guest code runs;
 * the assembly below reads the rest by offset.
 */
typedef struct Pm16Level
{
    uint32_t next;
    uint32_t handler;
    /* The flat stack below every frame of the host's that is live while it runs. */
    uint32_t flat_esp;
    uint32_t previous_field;
    struct Pm16Level *outer;
    Vm *vm;
    /* Where it starts, and how it ended. */
    GuestRegs regs;
} Pm16Level;

#define LEVEL_NEXT "0"
#define LEVEL_FLAT_ESP "8"
#define LEVEL_FIELD "12"
#define LEVEL_REGS "24"
_Static_assert(offsetof(Pm16Level, next) == 0, "LEVEL_NEXT");
_Static_assert(offsetof(Pm16Level, flat_esp) == 8, "LEVEL_FLAT_ESP");
_Static_assert(offsetof(Pm16Level, previous_field) == 12, "LEVEL_FIELD");
_Static_assert(offsetof(Pm16Level, regs) == 24, "LEVEL_REGS");

/* GuestRegs' offsets, for the resume. */
#define R_EAX "0"
#define R_EBX "4"
#define R_ECX "8"
#define R_EDX "12"
#define R_ESI "16"
#define R_EDI "20"
#define R_EBP "24"
#define R_ESP "28"
#define R_EIP "32"
#define R_EFLAGS "36"
#define R_CS "40"
#define R_SS "42"
#define R_DS "44"
#define R_ES "46"
#define R_FS "48"
#define R_GS "50"
_Static_assert(offsetof(GuestRegs, ebx) == 4 && offsetof(GuestRegs, ecx) == 8 &&
                   offsetof(GuestRegs, edx) == 12 && offsetof(GuestRegs, esi) == 16 &&
                   offsetof(GuestRegs, edi) == 20 && offsetof(GuestRegs, ebp) == 24 &&
                   offsetof(GuestRegs, esp) == 28 && offsetof(GuestRegs, eip) == 32 &&
                   offsetof(GuestRegs, eflags) == 36 && offsetof(GuestRegs, cs) == 40 &&
                   offsetof(GuestRegs, ss) == 42 && offsetof(GuestRegs, ds) == 44 &&
                   offsetof(GuestRegs, es) == 46 && offsetof(GuestRegs, fs) == 48 &&
                   offsetof(GuestRegs, gs) == 50,
               "the resume's offsets");

typedef struct
{
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    DWORD NumberParameters;
    DWORD ExceptionInformation[15];
} ExceptionRecord;

typedef struct
{
    DWORD ContextFlags;
    DWORD Debug[6];
    BYTE FloatSave[112];
    DWORD SegGs;
    DWORD SegFs;
    DWORD SegEs;
    DWORD SegDs;
    DWORD Edi;
    DWORD Esi;
    DWORD Ebx;
    DWORD Edx;
    DWORD Ecx;
    DWORD Eax;
    DWORD Ebp;
    DWORD Eip;
    DWORD SegCs;
    DWORD EFlags;
    DWORD Esp;
    DWORD SegSs;
} Context;

/* The thread block's flat stack field (ADR-268), read and written by the assembly below. */
uint32_t pm16_field;

/* The level whose guest code runs, or whose callout does. */
static Pm16Level *current;

/* An LDT set's request (0xF026): the first selector, the count, the descriptors. */
static DWORD request[2U + 2U * CPU_SEGMENTS_SET_MAX];

cpu_run_t pm16_enter(Pm16Level *level);
void pm16_resume(Pm16Level *level, const GuestRegs *regs) __attribute__((noreturn));
void pm16_leave(Pm16Level *level, cpu_run_t status) __attribute__((noreturn));
void pm16_entry(uint32_t ss, uint32_t sp);
extern const uint8_t pm16_relay[];
extern const uint8_t pm16_relay_end[];
extern const uint8_t pm16_resume_start[];
extern const uint8_t pm16_resume_end[];
extern const uint8_t pm16_landing[];

/*
 * The relay, from an entry stub: CS 001Bh and everything else the guest's,
 * [SS:SP] the entry's index, then its caller's IP and CS and arguments. It
 * keeps the guest's registers on the guest's own stack, which needs no free
 * register and nests, then takes the flat selectors (FS the thread block's,
 * for SEH and every Windows call) and the stack below the current level's
 * frames, and hands the guest's SS and SP to pm16_entry.
 */
__asm__(".text\n"
        ".globl _pm16_relay\n"
        "_pm16_relay:\n"
        "    pushl %ds\n"
        "    pushl %es\n"
        "    pushl %fs\n"
        "    pushl %gs\n"
        "    pushal\n"
        "    pushfl\n"
        "    movw %ss, %dx\n"
        "    movzwl %dx, %edx\n"
        "    movzwl %sp, %ecx\n"
        "    movl $0x23, %eax\n"
        "    movw %ax, %ds\n"
        "    movw %ax, %es\n"
        "    movl _pm16_field, %ebx\n"
        "    movl (%ebx), %ebx\n"
        "    movw %ax, %ss\n"
        "    movl %ebx, %esp\n"
        "    movw %ax, %gs\n"
        "    movl $0x33, %eax\n"
        "    movw %ax, %fs\n"
        "    cld\n"
        "    pushl %ecx\n"
        "    pushl %edx\n"
        "    call _pm16_entry\n"
        ".globl _pm16_relay_end\n"
        "_pm16_relay_end:\n");

/*
 * A level opens: the host's callee-saved registers kept, the flat stack
 * below them its own, the outer field and registration kept for its end.
 * It ends at the landing, from the relay (a return stub, or a callout's
 * stop) or from a fault's CONTEXT, with EBX the level and EAX how.
 */
__asm__(".text\n"
        ".globl _pm16_enter\n"
        "_pm16_enter:\n"
        "    pushl %ebp\n"
        "    pushl %ebx\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    movl 20(%esp), %ebx\n"
        "    movl %esp, " LEVEL_FLAT_ESP "(%ebx)\n"
        "    movl _pm16_field, %eax\n"
        "    movl (%eax), %ecx\n"
        "    movl %ecx, " LEVEL_FIELD "(%ebx)\n"
        "    movl %fs:0, %ecx\n"
        "    movl %ecx, " LEVEL_NEXT "(%ebx)\n"
        "    leal " LEVEL_REGS "(%ebx), %eax\n"
        "    pushl %eax\n"
        "    pushl %ebx\n"
        "    call _pm16_resume\n"
        ".globl _pm16_leave\n"
        "_pm16_leave:\n"
        "    movl 4(%esp), %ebx\n"
        "    movl 8(%esp), %eax\n"
        ".globl _pm16_landing\n"
        "_pm16_landing:\n"
        "    movl " LEVEL_FLAT_ESP "(%ebx), %esp\n"
        "    movl " LEVEL_FIELD "(%ebx), %ecx\n"
        "    movl _pm16_field, %edx\n"
        "    movl %ecx, (%edx)\n"
        "    movl " LEVEL_NEXT "(%ebx), %ecx\n"
        "    movl %ecx, %fs:0\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    popl %ebx\n"
        "    popl %ebp\n"
        "    ret\n");

/*
 * Guest code goes on from @p regs, in ring 3 and without the kernel: the
 * field names the level's flat stack, so that a fault lands below its
 * frames; the level's registration heads FS:[0]; DS, ES, EBX, ECX and the
 * return address are written below the guest's SP, popped after SS:ESP are
 * the guest's, and a far return takes CS:IP. ESP's high word stays as the
 * guest left it, which an IRET would not.
 */
__asm__(".text\n"
        ".globl _pm16_resume\n"
        "_pm16_resume:\n"
        ".globl _pm16_resume_start\n"
        "_pm16_resume_start:\n"
        "    movl 4(%esp), %edi\n"
        "    movl 8(%esp), %ebx\n"
        "    movl _pm16_field, %eax\n"
        "    movl " LEVEL_FLAT_ESP "(%edi), %ecx\n"
        "    movl %ecx, (%eax)\n"
        "    movl %edi, %fs:0\n"
        "    movl " R_ESP "(%ebx), %ecx\n"
        "    subw $24, %cx\n"
        "    movzwl %cx, %esi\n"
        "    movw " R_SS "(%ebx), %es\n"
        "    movzwl " R_DS "(%ebx), %eax\n"
        "    movl %eax, %es:0(%esi)\n"
        "    movzwl " R_ES "(%ebx), %eax\n"
        "    movl %eax, %es:4(%esi)\n"
        "    movl " R_EBX "(%ebx), %eax\n"
        "    movl %eax, %es:8(%esi)\n"
        "    movl " R_ECX "(%ebx), %eax\n"
        "    movl %eax, %es:12(%esi)\n"
        "    movl " R_EIP "(%ebx), %eax\n"
        "    movl %eax, %es:16(%esi)\n"
        "    movzwl " R_CS "(%ebx), %eax\n"
        "    movl %eax, %es:20(%esi)\n"
        "    pushl " R_EFLAGS "(%ebx)\n"
        "    popfl\n"
        "    movw " R_FS "(%ebx), %fs\n"
        "    movw " R_GS "(%ebx), %gs\n"
        "    movl " R_EAX "(%ebx), %eax\n"
        "    movl " R_EDX "(%ebx), %edx\n"
        "    movl " R_ESI "(%ebx), %esi\n"
        "    movl " R_EDI "(%ebx), %edi\n"
        "    movl " R_EBP "(%ebx), %ebp\n"
        "    movw " R_SS "(%ebx), %ss\n"
        "    movl %ecx, %esp\n"
        "    popl %ds\n"
        "    popl %es\n"
        "    popl %ebx\n"
        "    popl %ecx\n"
        "    lretl\n"
        ".globl _pm16_resume_end\n"
        "_pm16_resume_end:\n");

static uint32_t private_call(uint32_t id, uint32_t ecx, uint32_t edx)
{
    uint32_t answer = id;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(ecx), "+d"(edx) : : "memory", "cc");

    return answer;
}

/* Byte copies within the host's own memory: the programs link no C runtime to give memcpy. */
static void copy(void *to, const void *from, uint32_t size)
{
    __asm__ __volatile__("rep movsb" : "+D"(to), "+S"(from), "+c"(size) : : "memory");
}

static uint32_t dword_at(const uint8_t *bytes, uint32_t at)
{
    return (uint32_t) bytes[at] | ((uint32_t) bytes[at + 1] << 8) |
           ((uint32_t) bytes[at + 2] << 16) | ((uint32_t) bytes[at + 3] << 24);
}

static uint16_t word_at(const uint8_t *bytes, uint32_t at)
{
    return (uint16_t) (bytes[at] | (bytes[at + 1] << 8));
}

static void put_word(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t) (value & 0xFFU);
    bytes[1] = (uint8_t) ((value >> 8) & 0xFFU);
}

static cpu_step_t never_steps(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    (void) vm;
    (void) regs;
    (void) event;

    return CpuStepNotRun;
}

static bool read_linear(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    (void) vm;
    copy(out, (const void *) (uintptr_t) linear, size);

    return true;
}

static bool write_linear(Vm *vm, uint32_t linear, const void *bytes, uint32_t size)
{
    (void) vm;
    copy((void *) (uintptr_t) linear, bytes, size);

    return true;
}

static bool segments_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors)
{
    (void) vm;
    request[0] = first;
    request[1] = count;
    for (uint32_t at = 0; at < count; at++) {
        request[2U + 2U * at] = descriptors[at].low;
        request[3U + 2U * at] = descriptors[at].high;
    }

    return private_call(SYSCALL_LDT_SET, (uint32_t) (uintptr_t) request, 0) == 0;
}

static void segments_clear(Vm *vm, uint16_t first, uint32_t count)
{
    (void) vm;
    (void) private_call(SYSCALL_LDT_CLEAR, first, count);
}

/* The first free run of @p count slots in @p chunk, or CHUNK_SLOTS when there is none. */
static uint32_t free_slots(const MemoryChunk *chunk, uint32_t count)
{
    uint32_t run = 0;

    for (uint32_t at = 0; at < CHUNK_SLOTS; at++) {
        run = chunk->used[at] ? 0 : run + 1U;
        if (run == count) {
            return at + 1U - count;
        }
    }

    return CHUNK_SLOTS;
}

static bool memory_reserve(Vm *vm, uint32_t size, uint32_t *linear_out)
{
    uint32_t count = (size + SLOT_SIZE - 1U) / SLOT_SIZE;

    (void) vm;
    if (count == 0 || count > CHUNK_SLOTS) {
        return false;
    }
    for (uint32_t index = 0; index < CHUNKS_MOST; index++) {
        MemoryChunk *chunk = &memory_chunks[index];
        uint32_t first;

        if (chunk->base == 0) {
            void *at = VirtualAlloc(0, CHUNK_SLOTS * SLOT_SIZE, MEM_RESERVE, PAGE_NOACCESS);

            if (at == 0) {
                return false;
            }
            chunk->base = (uint32_t) (uintptr_t) at;
        }
        first = free_slots(chunk, count);
        if (first == CHUNK_SLOTS) {
            continue;
        }
        for (uint32_t at = first; at < first + count; at++) {
            chunk->used[at] = true;
        }
        chunk->span[first] = (uint16_t) count;
        *linear_out = chunk->base + first * SLOT_SIZE;

        return true;
    }

    return false;
}

static bool memory_commit(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;

    return VirtualAlloc((void *) (uintptr_t) linear, size, MEM_COMMIT, PAGE_READWRITE) != 0;
}

static void memory_release(Vm *vm, uint32_t linear)
{
    (void) vm;
    for (uint32_t index = 0; index < CHUNKS_MOST; index++) {
        MemoryChunk *chunk = &memory_chunks[index];
        uint32_t first;
        uint32_t count;

        if (chunk->base == 0 || linear < chunk->base ||
            linear - chunk->base >= CHUNK_SLOTS * SLOT_SIZE) {
            continue;
        }
        first = (linear - chunk->base) / SLOT_SIZE;
        count = chunk->span[first];
        if (count == 0) {
            return;
        }
        (void) VirtualFree((void *) (uintptr_t) linear, count * SLOT_SIZE, MEM_DECOMMIT);
        for (uint32_t at = first; at < first + count; at++) {
            chunk->used[at] = false;
        }
        chunk->span[first] = 0;
        return;
    }
}

static void *host_at(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;
    (void) size;

    return (void *) (uintptr_t) linear;
}

/* A block of entry stubs, in a code segment of its own. */
static bool entries_make(Vm *vm, uint16_t first_index, uint32_t count, CpuEntries *out)
{
    uint32_t size = ENTRY_HEAD + ENTRY_STRIDE * count;
    uint32_t base = 0;
    uint16_t selector = 0;

    if (count == 0 || count > (OFFSET_MASK - ENTRY_HEAD) / ENTRY_STRIDE ||
        !memory_reserve(vm, size, &base) || !memory_commit(vm, base, size) ||
        !cpu_selectors_alloc(vm, 1, &selector)) {
        return false;
    }

    uint8_t *code = (uint8_t *) (uintptr_t) base;
    uint32_t relay = (uint32_t) (uintptr_t) pm16_relay;

    code[0] = 0x66;
    code[1] = 0xEA;
    put_word(&code[2], relay & OFFSET_MASK);
    put_word(&code[4], relay >> 16);
    put_word(&code[6], FLAT_CODE);
    for (uint32_t at = 0; at < count; at++) {
        uint32_t stub = ENTRY_HEAD + ENTRY_STRIDE * at;

        code[stub] = 0x68;
        put_word(&code[stub + 1U], first_index + at);
        code[stub + 3U] = 0xE9;
        put_word(&code[stub + 4U], (0U - (stub + ENTRY_STRIDE)) & OFFSET_MASK);
    }

    CpuDescriptor descriptor = cpu_descriptor(base, size - 1U, CpuSegmentCode16);

    if (!cpu_segments_set(vm, selector, 1, &descriptor)) {
        return false;
    }
    out->selector = selector;
    out->first_offset = (uint16_t) ENTRY_HEAD;
    out->stride = (uint16_t) ENTRY_STRIDE;
    out->first_index = first_index;
    out->count = count;

    return true;
}

static void copy_regs(GuestRegs *to, const GuestRegs *from)
{
    copy(to, from, sizeof(*to));
}

static int pm16_fault(ExceptionRecord *record, void *frame, Context *context, void *dispatcher);

static cpu_run_t run(Vm *vm, GuestRegs *regs)
{
    Pm16Level level;

    level.handler = (uint32_t) (uintptr_t) pm16_fault;
    level.outer = current;
    level.vm = vm;
    copy_regs(&level.regs, regs);
    current = &level;

    cpu_run_t status = pm16_enter(&level);

    current = level.outer;
    copy_regs(regs, &level.regs);

    return status;
}

static const CpuBackend pm16_backend = {
    .step = never_steps,
    .read = read_linear,
    .write = write_linear,
    .segments_set = segments_set,
    .segments_clear = segments_clear,
    .memory_reserve = memory_reserve,
    .memory_commit = memory_commit,
    .memory_release = memory_release,
    .host_at = host_at,
    .run = run,
    .entries_make = entries_make,
};

/* A level ends with @p regs as where its guest code was. */
static void __attribute__((noreturn)) stop(Pm16Level *level, const GuestRegs *regs,
                                           cpu_run_t status)
{
    copy_regs(&level->regs, regs);
    pm16_leave(level, status);
}

/* Called by the relay only, on the level's flat stack: an entry, or a far call's return. */
void pm16_entry(uint32_t ss, uint32_t sp)
{
    Pm16Level *level = current;
    Vm *vm = level->vm;
    uint8_t saved[RELAY_SAVED];
    GuestRegs regs;

    regs.cs = 0;
    regs.eip = 0;
    regs.ss = (uint16_t) ss;
    regs.esp = sp;
    if (!cpu_read(vm, (uint16_t) ss, sp, saved, sizeof(saved))) {
        stop(level, &regs, CpuRunStopped);
    }
    regs.eflags = dword_at(saved, SAVED_FLAGS);
    regs.edi = dword_at(saved, SAVED_EDI);
    regs.esi = dword_at(saved, SAVED_ESI);
    regs.ebp = dword_at(saved, SAVED_EBP);
    regs.ebx = dword_at(saved, SAVED_EBX);
    regs.edx = dword_at(saved, SAVED_EDX);
    regs.ecx = dword_at(saved, SAVED_ECX);
    regs.eax = dword_at(saved, SAVED_EAX);
    regs.gs = word_at(saved, SAVED_GS);
    regs.fs = word_at(saved, SAVED_FS);
    regs.es = word_at(saved, SAVED_ES);
    regs.ds = word_at(saved, SAVED_DS);
    regs.esp = (dword_at(saved, SAVED_ESP) & ~OFFSET_MASK) | ((sp + RELAY_SAVED) & OFFSET_MASK);
    regs.eflags = vm->interrupts ? regs.eflags | FLAG_INTERRUPT : regs.eflags & ~FLAG_INTERRUPT;
    vm->stack_ss = regs.ss;
    vm->stack_esp = regs.esp;

    uint32_t index = word_at(saved, SAVED_INDEX);

    if (index == CPU_ENTRY_RETURN) {
        stop(level, &regs, CpuRunReturned);
    }

    CpuEvent event = {index, 0, 0};

    if (cpu_serve(vm, CpuStepEntry, &event, &regs) == CpuGoOn && cpu_resume_check(vm, &regs)) {
        pm16_resume(level, &regs);
    }
    stop(level, &regs, CpuRunStopped);
}

static bool inside_code(uint32_t eip, const uint8_t *start, const uint8_t *end)
{
    return eip >= (uint32_t) (uintptr_t) start && eip < (uint32_t) (uintptr_t) end;
}

static void regs_of(GuestRegs *regs, const Context *context)
{
    regs->eax = context->Eax;
    regs->ebx = context->Ebx;
    regs->ecx = context->Ecx;
    regs->edx = context->Edx;
    regs->esi = context->Esi;
    regs->edi = context->Edi;
    regs->ebp = context->Ebp;
    regs->esp = context->Esp;
    regs->eip = context->Eip;
    regs->eflags = context->EFlags;
    regs->cs = (uint16_t) context->SegCs;
    regs->ss = (uint16_t) context->SegSs;
    regs->ds = (uint16_t) context->SegDs;
    regs->es = (uint16_t) context->SegEs;
    regs->fs = (uint16_t) context->SegFs;
    regs->gs = (uint16_t) context->SegGs;
}

static void context_of(Context *context, const GuestRegs *regs)
{
    context->Eax = regs->eax;
    context->Ebx = regs->ebx;
    context->Ecx = regs->ecx;
    context->Edx = regs->edx;
    context->Esi = regs->esi;
    context->Edi = regs->edi;
    context->Ebp = regs->ebp;
    context->Esp = regs->esp;
    context->Eip = regs->eip;
    context->EFlags = regs->eflags;
    context->SegCs = regs->cs;
    context->SegSs = regs->ss;
    context->SegDs = regs->ds;
    context->SegEs = regs->es;
    context->SegFs = regs->fs;
    context->SegGs = regs->gs;
}

/* The instruction at CS:IP, as many of its bytes as its segment holds. */
static bool instruction_at(Vm *vm, const GuestRegs *regs, Decode16Instruction *out)
{
    uint8_t bytes[DECODE16_INSTRUCTION_MAX];
    uint32_t available = 0;

    while (available < sizeof(bytes) &&
           cpu_read(vm, regs->cs, (regs->eip + available) & OFFSET_MASK, &bytes[available], 1)) {
        available++;
    }

    return decode16(bytes, available, regs, out);
}

/*
 * What guest code's fault is, and the callout that serves it: an INT n the
 * gate refused, HLT, a port, or any other fault as raised. CLI and STI the
 * backend serves itself, against the virtual interrupt flag, and answers
 * CpuStepNotRun: nothing for a callout. The answer is the CPU interface's,
 * step and event.
 */
static cpu_step_t step_of(Vm *vm, const ExceptionRecord *record, GuestRegs *regs, CpuEvent *event)
{
    uint32_t vector = record->NumberParameters >= 4 ? record->ExceptionInformation[2] : 0;
    uint32_t error = record->NumberParameters >= 4 ? record->ExceptionInformation[3] : 0;
    Decode16Instruction instruction;

    event->vector = vector;
    event->error = error;
    event->address = vector == VECTOR_PAGE_FAULT ? record->ExceptionInformation[1] : 0;
    if (record->ExceptionCode == CODE_BREAKPOINT) {
        event->vector = 3;
        return CpuStepInterrupt;
    }
    if (vector != VECTOR_GENERAL_PROTECTION || !instruction_at(vm, regs, &instruction)) {
        return CpuStepFault;
    }
    if ((error & 7U) == ERROR_SOFTWARE_INTERRUPT) {
        if (instruction.kind != Decode16Interrupt || instruction.vector != error >> 3) {
            return CpuStepFault;
        }
        regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;
        event->vector = instruction.vector;
        return CpuStepInterrupt;
    }
    if (error != 0) {
        return CpuStepFault;
    }
    switch (instruction.kind) {
    case Decode16Cli:
    case Decode16Sti:
        vm->interrupts = instruction.kind == Decode16Sti;
        regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;
        return CpuStepNotRun;
    case Decode16Halt:
        regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;
        return CpuStepHalt;
    case Decode16Port:
        event->address = instruction.port_in_dx ? (regs->edx & OFFSET_MASK) : instruction.port;
        return CpuStepPort;
    case Decode16Interrupt:
        regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;
        event->vector = instruction.vector;
        return CpuStepInterrupt;
    default:
        return CpuStepFault;
    }
}

/*
 * The level's SEH handler: a fault in its guest code, or in the relay and
 * resume while they hold the guest's stack, is served by the callouts.
 * Either the CONTEXT goes back into guest code, or it lands where the level
 * ends; it never jumps itself, so the dispatch's own frame is undone first.
 * Anything else is no fault of guest code's and goes on to the next frame.
 */
static int pm16_fault(ExceptionRecord *record, void *frame, Context *context, void *dispatcher)
{
    Pm16Level *level = (Pm16Level *) frame;
    GuestRegs regs;
    CpuEvent event;

    (void) dispatcher;
    if ((record->ExceptionFlags & UNWINDING) != 0 || level != current) {
        return CONTINUE_SEARCH;
    }
    if ((context->SegCs & SELECTOR_TABLE) == 0 &&
        !inside_code(context->Eip, pm16_relay, pm16_relay_end) &&
        !inside_code(context->Eip, pm16_resume_start, pm16_resume_end)) {
        return CONTINUE_SEARCH;
    }
    regs_of(&regs, context);

    cpu_step_t step = step_of(level->vm, record, &regs, &event);

    if ((step == CpuStepNotRun || cpu_serve(level->vm, step, &event, &regs) == CpuGoOn) &&
        cpu_resume_check(level->vm, &regs)) {
        context_of(context, &regs);
        context->EFlags = (regs.eflags & CPU_RESUME_FLAGS) | FLAGS_RESUMED;
        return CONTINUE_EXECUTION;
    }
    copy_regs(&level->regs, &regs);
    context->Eip = (DWORD) (uintptr_t) pm16_landing;
    context->Esp = level->flat_esp;
    context->Ebx = (DWORD) (uintptr_t) level;
    context->Eax = CpuRunStopped;
    context->SegCs = FLAT_CODE;
    context->SegSs = 0x23;
    context->SegDs = 0x23;
    context->SegEs = 0x23;
    context->SegGs = 0x23;
    context->SegFs = 0x33;
    context->EFlags = FLAGS_RESUMED;

    return CONTINUE_EXECUTION;
}

bool pm16_start(Vm *vm, CpuSegments *segments)
{
    CpuEntries back;

    pm16_field = private_call(SYSCALL_FLAT_STACK_FIELD, 0, 0);
    if (pm16_field == 0) {
        return false;
    }
    vm->backend = &pm16_backend;
    vm->backend_context = 0;
    vm->interrupts = true;
    cpu_segments_start(vm, segments);

    return cpu_entries_make(vm, CPU_ENTRY_RETURN, 1, &back);
}
