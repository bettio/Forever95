/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_CPU_H_
#define _VMHOST_CPU_H_

/*
 * The VM host's CPU interface (ADR-273, ADR-276): what the layers above ask
 * of whatever runs guest code. The kernel's V86 monitor and LDT run it, an
 * emulator could on another machine, and a script does in the host tests.
 *
 * In real mode a segment is a paragraph and the guest's memory is its low
 * megabyte, reached by copies, never by a pointer, as the kernel reaches a
 * program's (ADR-065): to the host's own C, its first byte is address 0. In
 * protected mode a segment is a selector of the VM's own descriptor table,
 * whose memory the backend gives from the host's arena; byte buffers there
 * may be handed to the host's calls by pointer. A DPMI client's VM has both:
 * its code goes from one mode to the other, its low megabyte stays (ADR-336).
 * Pure: no Windows call, no C runtime.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The guest's registers, as the kernel's virtual-8086 block begins (ADR-270). */
typedef struct
{
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t esi;
    uint32_t edi;
    uint32_t ebp;
    uint32_t esp;
    uint32_t eip;
    uint32_t eflags;
    uint16_t cs;
    uint16_t ss;
    uint16_t ds;
    uint16_t es;
    uint16_t fs;
    uint16_t gs;
} GuestRegs;

_Static_assert(sizeof(GuestRegs) == 52, "the kernel's block starts with these 52 bytes");

/* What ended a step of guest code. */
typedef enum
{
    CpuStepNotRun,
    CpuStepInterrupt,
    CpuStepPort,
    CpuStepHalt,
    CpuStepFault,
    /* A module entry's stub was called: the event's vector is its index. */
    CpuStepEntry,
    /* A far call into guest code came back to its return stub. */
    CpuStepReturned,
    /*
     * A timed run stopped (Vm.timed): its deadline came, or the guest turned
     * its interrupts on with CPU_FLAG_WINDOW asked. The event's vector says
     * which (CPU_STOPPED_*), IP at the next instruction.
     */
    CpuStepStopped
} cpu_step_t;

/* What a callout wants once it has served its event. */
typedef enum
{
    CpuGoOn,
    CpuStop
} cpu_next_t;

/* What ended a step beside its kind, as the kernel's block carries it. */
typedef struct
{
    uint32_t vector;
    uint32_t error;
    uint32_t address;
} CpuEvent;

typedef struct Vm Vm;

/* How a level of guest code, a task's run or a far call into it, ended. */
typedef enum
{
    CpuRunNotRun,
    CpuRunStopped,
    CpuRunReturned
} cpu_run_t;

/* A block of entry stubs in guest code: entry i is at selector : first_offset + i * stride. */
typedef struct
{
    uint16_t selector;
    uint16_t first_offset;
    uint16_t stride;
    uint16_t first_index;
    uint32_t count;
} CpuEntries;

/* The index of the stub every far call into guest code returns to. */
#define CPU_ENTRY_RETURN 0xFFFFU
/* How deep calls into guest code may nest: the flat stack below them has no guard page. */
#define CPU_DEPTH_MAX 16U

/* A descriptor as the processor reads it from a descriptor table, on any host. */
typedef struct
{
    uint32_t low;
    uint32_t high;
} CpuDescriptor;

/* How a backend runs guest code and reaches its memory. */
typedef struct
{
    cpu_step_t (*step)(Vm *vm, GuestRegs *regs, CpuEvent *event);
    bool (*read)(Vm *vm, uint32_t linear, void *out, uint32_t size);
    bool (*write)(Vm *vm, uint32_t linear, const void *bytes, uint32_t size);
    /*
     * Protected mode's, NULL in a real-mode backend. A set takes every
     * descriptor or none; a clear always succeeds.
     */
    bool (*segments_set)(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors);
    void (*segments_clear)(Vm *vm, uint16_t first, uint32_t count);
    /*
     * Memory past a real-mode guest's megabyte. It is reserved (address space
     * only), committed in pages, and released whole; host_at answers the
     * host's own pointer to committed guest memory. NULL where nothing asks.
     */
    bool (*memory_reserve)(Vm *vm, uint32_t size, uint32_t *linear_out);
    bool (*memory_commit)(Vm *vm, uint32_t linear, uint32_t size);
    void (*memory_release)(Vm *vm, uint32_t linear);
    void *(*host_at)(Vm *vm, uint32_t linear, uint32_t size);
    /*
     * Runs guest code from @p regs, serving the callouts itself, until one
     * stops it or a far call into it comes back; NULL in a backend that steps.
     */
    cpu_run_t (*run)(Vm *vm, GuestRegs *regs);
    /* Writes @p count entry stubs for the indices from @p first_index into guest code. */
    bool (*entries_make)(Vm *vm, uint16_t first_index, uint32_t count, CpuEntries *out);
    /* The bytes a program may still be given of that memory; NULL where nothing asks. */
    uint32_t (*memory_free)(Vm *vm);
    /* What is at @p linear cut to its first @p size bytes, whole pages: the rest is free again. */
    void (*memory_shrink)(Vm *vm, uint32_t linear, uint32_t size);
    /* The coprocessor's status word as guest code left it, read while none runs; NULL where nothing
     * can read it from outside. */
    uint16_t (*coprocessor_status)(Vm *vm);
    /* The errors that it holds forgotten, as FNCLEX does; NULL where nothing asks. */
    void (*coprocessor_clear)(Vm *vm);
} CpuBackend;

/* What leaves guest code, for the layer above to serve. */
typedef struct
{
    /* INT n, INT 3 or INTO, IP past it. */
    cpu_next_t (*interrupt)(Vm *vm, uint8_t vector, GuestRegs *regs);
    /* IN, OUT, INS or OUTS, IP at it, for the callee to do and pass. */
    cpu_next_t (*port)(Vm *vm, uint16_t port, GuestRegs *regs);
    /* HLT, IP past it. */
    cpu_next_t (*halt)(Vm *vm, GuestRegs *regs);
    /* Any other fault, as it was raised. */
    cpu_next_t (*fault)(Vm *vm, const CpuEvent *event, GuestRegs *regs);
    /*
     * A module entry @p index was called: SS:SP at the caller's IP and CS, its
     * arguments above them. The callee leaves in @p regs where the guest goes
     * on, a far return (cpu_far_return) or anywhere else.
     */
    cpu_next_t (*entry)(Vm *vm, uint32_t index, GuestRegs *regs);
    /* A timed run stopped for @p reason (CPU_STOPPED_*); without this callout the run goes on. */
    cpu_next_t (*stopped)(Vm *vm, uint32_t reason, GuestRegs *regs);
} CpuCallouts;

/*
 * Part of the megabyte that no memory is behind for now: a card's, which has
 * to see each byte read and written. The guest's own accesses fault, and the
 * host's copies of guest memory go through these (ADR-364).
 */
typedef struct
{
    uint32_t linear;
    uint32_t size;
    uint8_t (*read)(void *context, uint32_t at);
    void (*write)(void *context, uint32_t at, uint8_t value);
} CpuClosed;

typedef enum
{
    CpuModeReal,
    CpuModeProtected
} cpu_mode_t;

/* The LDT's selectors: every index a table can hold. */
#define CPU_SELECTORS 8192U
/* Index @p index's selector: the table bit, privilege 3. */
#define CPU_SELECTOR(index) ((uint16_t) (((uint32_t) (index) << 3) | 7U))
#define CPU_SELECTOR_INDEX(selector) ((uint32_t) (selector) >> 3)

/* The VM's descriptor table, bit for bit as the backend holds it, and which selectors are taken. */
typedef struct
{
    CpuDescriptor entries[CPU_SELECTORS];
    uint32_t taken[CPU_SELECTORS / 32U];
} CpuSegments;

/* A 32-bit one is Big: its code's operands and addresses, or its stack's pointer, are 32 bits. */
typedef enum
{
    CpuSegmentCode16,
    CpuSegmentData16,
    CpuSegmentCode32,
    CpuSegmentData32
} cpu_segment_t;

/*
 * A DPMI client between a PUSHF with a CLI right behind it and the POPF for
 * those flags, which is to give it its interrupts back (protected.c).
 */
typedef struct
{
    /* The steps that the POPF may still be away; 0 while there is no such section. */
    uint32_t left;
    /* Where the flags are. */
    uint16_t ss;
    uint32_t esp;
    /* The next instruction is that POPF, or it is a PUSHF. */
    bool popf_next;
    bool pushf_next;
} CpuSection;

struct Vm
{
    const CpuBackend *backend;
    void *backend_context;
    const CpuCallouts *callouts;
    void *callouts_context;
    /* What is closed of the megabyte; NULL while nothing is. */
    const CpuClosed *closed;
    void *closed_context;
    /* Real mode unless cpu_segments_start made it protected. */
    cpu_mode_t mode;
    CpuSegments *segments;
    /*
     * A DPMI client's VM, which a zeroed one is not: it has its low megabyte
     * in either mode, and where the client is a 32-bit one, its protected-mode
     * code's offsets and counts are whole registers, its frames doublewords.
     */
    bool low;
    bool wide;
    /* An STI turned the interrupts on: the window it opens waits for one more instruction. */
    bool shadow;
    /* A POPF gives a client its interrupts back, which it does not on Windows 95 (ADR-719). */
    bool popf_restores;
    CpuSection section;
    /* The return stub's address, once cpu_entries_make has written it. */
    uint16_t return_cs;
    uint16_t return_ip;
    /* Where guest code last left its stack: a call into it goes on below. */
    uint16_t stack_ss;
    uint32_t stack_esp;
    /* Calls into guest code open now. */
    uint32_t depth;
    /*
     * The guest's interrupt flag, virtual: CLI and STI in protected-mode
     * guest code change this, never the processor's (W1 Q101IOPL), and an
     * entry sees it in the flags it is given.
     */
    bool interrupts;
    /*
     * Whether a step stops at @p until, a time on GetTickCount's clock, or
     * when CPU_FLAG_WINDOW is asked: a zeroed VM runs untimed, as before.
     */
    bool timed;
    uint32_t until;
};

/* The low megabyte: the whole of a real-mode guest's memory. */
#define CPU_MEMORY_SIZE 0x100000U

/* How far one real-mode segment reaches. */
#define CPU_SEGMENT_SIZE 0x10000U

#define CPU_FLAG_CARRY 0x0001U
#define CPU_FLAG_ZERO 0x0040U
#define CPU_FLAG_TRAP 0x0100U
#define CPU_FLAG_INTERRUPT 0x0200U
#define CPU_FLAG_DIRECTION 0x0400U
/*
 * The interrupt window, asked in a timed step's flags: the step stops when the
 * guest turns its interrupts on. It is never in the flags a step gives back.
 */
#define CPU_FLAG_WINDOW 0x100000U

/* Why a timed step stopped: CpuStepStopped's vector. */
#define CPU_STOPPED_DEADLINE 1U
#define CPU_STOPPED_WINDOW 2U

/**
 * @brief The linear address of @p size bytes at @p segment : @p offset
 *
 * The bytes must lie inside both the segment and the megabyte: nothing is
 * mapped past it, so the processor's wrap at 1 MiB is not followed.
 *
 * @return Whether there is such a range
 */
bool cpu_linear(uint16_t segment, uint32_t offset, uint32_t size, uint32_t *linear_out);

/**
 * @brief The linear address of @p size bytes at @p segment : @p offset in
 * @p vm's mode: a paragraph's (cpu_linear) in real mode, a selector's in
 * protected mode, inside the descriptor's limit, expanding up or down.
 */
bool cpu_segment_linear(const Vm *vm, uint16_t segment, uint32_t offset, uint32_t size,
                        uint32_t *linear_out);

/** @brief Whether @p vm's code is a 32-bit client's, in protected mode now. */
bool cpu_is_wide(const Vm *vm);

/** @brief An offset or a count in a register, as @p vm's code means it: its low 16 bits, or all. */
uint32_t cpu_offset(const Vm *vm, uint32_t value);

/** @brief Answer @p value in @p reg as @p vm's code reads it: in its low 16 bits, or all of it. */
void cpu_answer(const Vm *vm, uint32_t *reg, uint32_t value);

/** @brief Whether @p segment names a Big descriptor; never in real mode. */
bool cpu_segment_big(const Vm *vm, uint16_t segment);

/**
 * @brief The host's pointer to @p size bytes at @p selector : @p offset of a
 * protected-mode VM, for a byte buffer handed to a host call; NULL in real
 * mode, outside the segment, or for writing anything but writable data.
 * Valid until guest code runs again.
 */
void *cpu_host_at(Vm *vm, uint16_t selector, uint32_t offset, uint32_t size, bool write);

/**
 * @brief The host's pointer to the NUL-ended string at @p selector :
 * @p offset, its length in @p length_out; NULL when no NUL comes before the
 * segment's end.
 */
const char *cpu_string_at(Vm *vm, uint16_t selector, uint32_t offset, uint32_t *length_out);

/**
 * @brief Copy @p size bytes out of guest memory at @p segment : @p offset
 */
bool cpu_read(Vm *vm, uint16_t segment, uint32_t offset, void *out, uint32_t size);

/**
 * @brief Copy @p size bytes into guest memory at @p segment : @p offset
 */
bool cpu_write(Vm *vm, uint16_t segment, uint32_t offset, const void *bytes, uint32_t size);

/**
 * @brief A guest word, its low byte first, whatever the host's own order
 */
bool cpu_read16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t *value_out);

bool cpu_write16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t value);

/**
 * @brief The four again for what is the host's own in the guest's memory (a
 * PSP, the arena's chain, the vectors, the BIOS's data): by paragraph in a VM
 * with a low megabyte, whatever mode its code is in now; as they are in any
 * other, whose own structures are where its segments are.
 */
bool cpu_low_read(Vm *vm, uint16_t segment, uint32_t offset, void *out, uint32_t size);

bool cpu_low_write(Vm *vm, uint16_t segment, uint32_t offset, const void *bytes, uint32_t size);

bool cpu_low_read16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t *value_out);

bool cpu_low_write16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t value);

/**
 * @brief Push a word on the guest's stack, SS:SP, as the processor would:
 * SS:ESP where SS is Big
 */
bool cpu_push16(Vm *vm, GuestRegs *regs, uint16_t value);

/** @brief The word at SS:SP, SP up by 2 inside its segment. */
bool cpu_pop16(Vm *vm, GuestRegs *regs, uint16_t *value_out);

/** @brief The same of a frame's field: a word, or a doubleword where @p vm's code is wide. */
bool cpu_push(Vm *vm, GuestRegs *regs, uint32_t value);

bool cpu_pop(Vm *vm, GuestRegs *regs, uint32_t *value_out);

/** @brief A far return, as RETF @p bytes: IP and CS from SS:SP, then @p bytes of arguments dropped.
 */
bool cpu_far_return(Vm *vm, GuestRegs *regs, uint16_t bytes);

/**
 * @brief Enter the handler at @p segment : @p offset as the processor enters
 * one: FLAGS, CS and IP pushed, IF and TF cleared
 */
bool cpu_interrupt_enter(Vm *vm, GuestRegs *regs, uint16_t segment, uint32_t offset);

/**
 * @brief @p size bytes past the megabyte, reserved and committed in one step,
 * for the backend's memory_release to give back
 *
 * @return false when there are none, and nothing was taken
 */
bool cpu_memory_take(Vm *vm, uint32_t size, uint32_t *linear_out);

/** @brief Copy @p size bytes of guest memory by linear address, to a place that may overlap them */
bool cpu_memory_copy(Vm *vm, uint32_t to, uint32_t from, uint32_t size);

/** @brief The callout for one step's event; a step that has none stops. */
cpu_next_t cpu_serve(Vm *vm, cpu_step_t step, const CpuEvent *event, GuestRegs *regs);

/**
 * @brief Have the backend write @p count entry stubs from @p first_index;
 * CPU_ENTRY_RETURN's single stub becomes every far call's return address.
 */
bool cpu_entries_make(Vm *vm, uint16_t first_index, uint32_t count, CpuEntries *out);

/**
 * @brief Call guest code at @p cs : @p ip far, on the stack @p regs names,
 * with @p count words pushed in order as a Pascal caller pushes them (a
 * doubleword's high word first), then the return stub's address. Calls may
 * nest, CPU_DEPTH_MAX deep. Returned leaves the callee's DX:AX in @p regs and
 * SP past what it popped; Stopped means a callout ended the call.
 */
cpu_run_t cpu_call_far(Vm *vm, GuestRegs *regs, uint16_t cs, uint16_t ip, const uint16_t *words,
                       uint32_t count);

/**
 * @brief The coprocessor's status word as guest code left it, in a callout
 *
 * @return False when the backend cannot tell without running guest code
 */
bool cpu_coprocessor_status(Vm *vm, uint16_t *status_out);

/** @brief The coprocessor's errors forgotten, in a callout, where the backend can */
void cpu_coprocessor_clear(Vm *vm);

/**
 * @brief Run guest code from @p regs, serving each event, until a callout stops it
 *
 * @return Whether a callout stopped it; false when the backend could not run
 */
bool cpu_run(Vm *vm, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_CPU_H_ */
