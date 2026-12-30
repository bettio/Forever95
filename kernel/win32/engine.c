/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The kernel's side of W32HOST, the emulator that runs a Win32 program's code
 * where the processor cannot, or, on a PC, in the processor's place, so that
 * the two can be held to each other (ADR-960, ADR-961).
 *
 * No kernel for a PC has this file. It is in a second one, for tests, linked
 * from the first one's object files: the linker (--wrap) has the calls of six
 * functions come here, to the __wrap_ ones, and what they are in the first
 * kernel is __real_ here. The first kernel's sources know nothing of it.
 *
 * The rest of the kernel deals with a program on W32HOST as with any other. It
 * finds the program's registers in a trap frame at the place where the
 * processor would have left one, and changes them there. Only here is it known
 * that the frame was W32HOST's own a moment ago, and is again before it is
 * returned with.
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "address_space.h"
#include "cpu.h"
#include "fpu.h"
#include "frames.h"
#include "gdt.h"
#include "idt.h"
#include "kernel_stacks.h"
#include "libk.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "process.h"
#include "serial.h"
#include "syscall.h"
#include "thread.h"
#include "trap_frame.h"
#include "user_access.h"
#include "user_startup.h"
#include "vm_host.h"
#include "w32host_call.h"

#define PAGE_FAULT_VECTOR 14U
#define PAGE_FAULT_PRESENT 0x1U
#define PAGE_FAULT_WRITE 0x2U
#define DEBUG_VECTOR 1U

/* What the emulator needs free below a block: its calls of the kernel and an engine's of itself. */
#define STACK_LEAST 0x2000U
/* A compiler keeps what it loads sixteen bytes at a time on its stack. */
#define BLOCK_ALIGNMENT 16U

_Static_assert(W32HOST_AREAS + KERNEL_STACK_SLOTS * W32HOST_AREA_SIZE == W32HOST_END,
               "every kernel stack's thread has an area");
_Static_assert(W32HOST_CALL_STOPPED / SYSCALL_NAMESPACE_SIZE == SYSCALL_PRIVATE_NAMESPACE,
               "an ID that no DLL can have");
_Static_assert(sizeof(((W32HostBlock *) NULL)->x87) == sizeof(FpuState), "both are FNSAVE's");

/*
 * What is kept of a depth in calls into the program. The emulator has stopped at
 * every one but the deepest, each time in the call to which it returns.
 */
typedef struct
{
    /* The emulator's own frame, while the program's is in its place. */
    TrapFrame native;
    uint32_t stack;
    uint32_t block;
} Level;

/* A thread whose program the emulator runs; its frame holds nothing else. */
typedef struct
{
    AddressSpace *space;
    uint32_t area;
    /* The page_changes that its emulator has heard of. */
    uint32_t changes_told;
    Level levels[THREAD_USER_CALL_DEPTH + 1];
} Emulated;

_Static_assert(sizeof(Emulated) <= PHYS_FRAME_SIZE, "a frame holds it");

/* By the slot of the thread's kernel stack; NULL for a thread that the processor runs. */
static Emulated *emulated_threads[KERNEL_STACK_SLOTS];

/* How often a page has gone or lost a right, in any space: an engine keeps what it was told. */
static uint32_t page_changes;
static void (*flush_pages)(void);

/* W32HOST's image, whole pages of the kernel's own (engine_image.S). */
extern const uint8_t w32host_image[];
extern const uint8_t w32host_image_end[];

thread_error_t __real_thread_create(Win32Process *process, AddressSpace *space, uint32_t stack_size,
                                    Thread **thread_out);
thread_error_t __wrap_thread_create(Win32Process *process, AddressSpace *space, uint32_t stack_size,
                                    Thread **thread_out);
void __real_kernel_stack_unmap(VmSpace *kernel, uint32_t slot);
void __wrap_kernel_stack_unmap(VmSpace *kernel, uint32_t slot);
size_t __real_address_space_destroy(AddressSpace *space);
size_t __wrap_address_space_destroy(AddressSpace *space);
void __real_syscall_dispatch(TrapFrame *frame);
void __wrap_syscall_dispatch(TrapFrame *frame);
void __real_process_fault(TrapFrame *frame, uint32_t cr2);
void __wrap_process_fault(TrapFrame *frame, uint32_t cr2);
void engine_enter(TrapFrame *frame);

static W32HostImage image_header(void)
{
    W32HostImage header;

    memcpy(&header, w32host_image, sizeof(header));

    return header;
}

static Emulated *emulated_of(const Thread *thread)
{
    if (thread == NULL || thread->kernel_stack.top == 0) {
        return NULL;
    }

    return emulated_threads[(thread->kernel_stack.base - VM_KERNEL_STACKS_BASE) /
                            KERNEL_STACK_SLOT_SIZE];
}

static bool is_in_image(uint32_t address)
{
    return address - W32HOST_BASE < W32HOST_AREAS - W32HOST_BASE;
}

static bool is_in_emulator(uint32_t address)
{
    return address - W32HOST_BASE < W32HOST_END - W32HOST_BASE;
}

/* A page of the emulator's with @p size bytes from @p from at its start, and zeros. */
static bool give_page(AddressSpace *space, uint32_t page, const uint8_t *from, uint32_t size)
{
    uint32_t frame;

    if (frame_alloc(space->allocator, &frame) != PhysOk) {
        return false;
    }
    memcpy(phys_to_virt(frame), from, size);
    if (vm_map_page(&space->vm, page, frame, VmPageWritable | VmPageUser) != VmOk) {
        frame_free(space->allocator, frame);
        return false;
    }

    return true;
}

static void take_pages(AddressSpace *space, uint32_t from, uint32_t end)
{
    for (uint32_t page = from; page < end; page += VM_PAGE_SIZE) {
        uint32_t frame;

        if (vm_unmap_page(&space->vm, page, &frame) == VmOk) {
            frame_free(space->allocator, frame);
        }
    }
}

static bool has_image(const AddressSpace *space)
{
    return vm_lookup(&space->vm, W32HOST_BASE, NULL, NULL);
}

/* What it only reads is the kernel's own copy, and stays when the process has gone. */
static void take_image(AddressSpace *space)
{
    W32HostImage header = image_header();

    vm_unmap_range(&space->vm, W32HOST_BASE, header.data);
    take_pages(space, W32HOST_BASE + header.data, W32HOST_BASE + header.end);
}

/*
 * The region map hears nothing of it: a program that asks what is where finds
 * what it would find without.
 */
static bool give_image(AddressSpace *space)
{
    W32HostImage header = image_header();
    uint32_t size = (uint32_t) (w32host_image_end - w32host_image);

    for (uint32_t at = 0; at < header.end; at += VM_PAGE_SIZE) {
        bool given;

        if (at < header.data) {
            given = vm_map_page(&space->vm, W32HOST_BASE + at,
                                (uint32_t) (uintptr_t) &w32host_image[at], VmPageUser) == VmOk;
        } else {
            uint32_t left = at < size ? size - at : 0;

            given = give_page(space, W32HOST_BASE + at, &w32host_image[at],
                              left < VM_PAGE_SIZE ? left : VM_PAGE_SIZE);
        }
        if (!given) {
            take_image(space);
            return false;
        }
    }

    return true;
}

static void flush_and_count(void)
{
    page_changes++;
    flush_pages();
}

/* From now on every change of a page is counted, @p space's among them. */
static void watch_pages(AddressSpace *space)
{
    VmSpace *kernel = paging_kernel_space();

    if (flush_pages == NULL) {
        flush_pages = kernel->invalidate;
        kernel->invalidate = flush_and_count;
    }
    space->vm.invalidate = flush_and_count;
}

/*
 * Any Win32 program's, our own too, but not a VM host's: DOSHOST.EXE and
 * W16HOST.EXE run their guest's code on an engine themselves. A native
 * component is told by its having no such image, for it gets its thread before
 * the process is known as one.
 */
static bool runs_emulated(Win32Process *process)
{
    return process_loaded_image_of(process)->entry_point != 0 &&
           process_vm_host_program(process)->kind == PeFileOther;
}

static void take_area(uint32_t slot)
{
    Emulated *own = emulated_threads[slot];
    AddressSpace *space = own->space;

    emulated_threads[slot] = NULL;
    take_pages(space, own->area + W32HOST_STACK_AT, own->area + W32HOST_OWN_END);
    frame_free(space->allocator, virt_to_phys_kernel_direct(own));
}

static bool give_area(AddressSpace *space, const Thread *thread)
{
    uint32_t slot = (thread->kernel_stack.base - VM_KERNEL_STACKS_BASE) / KERNEL_STACK_SLOT_SIZE;
    W32HostThread given = {thread->tib, sizeof(Win32ThreadBlock)};
    uint32_t frame;

    if (frame_alloc(space->allocator, &frame) != PhysOk) {
        return false;
    }

    Emulated *own = phys_to_virt(frame);

    own->space = space;
    own->area = W32HOST_AREAS + slot * W32HOST_AREA_SIZE;
    own->changes_told = page_changes;
    emulated_threads[slot] = own;
    for (uint32_t at = W32HOST_STACK_AT; at < W32HOST_OWN_END; at += VM_PAGE_SIZE) {
        if (!give_page(space, own->area + at, (const uint8_t *) &given,
                       at == W32HOST_OWN_AT ? (uint32_t) sizeof(given) : 0)) {
            take_area(slot);
            return false;
        }
    }

    return true;
}

/*
 * The first thread of a program brings the emulator into its process, before
 * anything is counted of what the program itself takes, and every thread gets
 * an area.
 */
thread_error_t __wrap_thread_create(Win32Process *process, AddressSpace *space, uint32_t stack_size,
                                    Thread **thread_out)
{
    if (runs_emulated(process) && !has_image(space)) {
        watch_pages(space);
        if (!give_image(space)) {
            return ThreadNoMemory;
        }
        serial_write("W32HOST: pid=");
        serial_write_dec(process_id(process));
        serial_putc('\n');
    }

    thread_error_t error = __real_thread_create(process, space, stack_size, thread_out);

    if (error == ThreadOk && has_image(space) && !give_area(space, *thread_out)) {
        thread_destroy(space, *thread_out);
        *thread_out = NULL;
        error = ThreadNoMemory;
    }

    return error;
}

/* The last of what a thread gives back: nothing of its goes on into the program after this. */
void __wrap_kernel_stack_unmap(VmSpace *kernel, uint32_t slot)
{
    if (slot < KERNEL_STACK_SLOTS && emulated_threads[slot] != NULL) {
        take_area(slot);
    }
    __real_kernel_stack_unmap(kernel, slot);
}

size_t __wrap_address_space_destroy(AddressSpace *space)
{
    if (has_image(space)) {
        take_image(space);
    }

    return __real_address_space_destroy(space);
}

static void put_registers(W32HostBlock *block, const TrapFrame *frame)
{
    block->eax = frame->eax;
    block->ebx = frame->ebx;
    block->ecx = frame->ecx;
    block->edx = frame->edx;
    block->esi = frame->esi;
    block->edi = frame->edi;
    block->ebp = frame->ebp;
    block->esp = frame->user_esp;
    block->eip = frame->eip;
    block->eflags = frame->eflags;
    block->cs = (uint16_t) frame->cs;
    block->ss = (uint16_t) frame->user_ss;
    block->ds = (uint16_t) frame->ds;
    block->es = (uint16_t) frame->es;
    block->fs = (uint16_t) frame->fs;
    block->gs = (uint16_t) frame->gs;
}

static void take_registers(TrapFrame *frame, const W32HostBlock *block)
{
    frame->eax = block->eax;
    frame->ebx = block->ebx;
    frame->ecx = block->ecx;
    frame->edx = block->edx;
    frame->esi = block->esi;
    frame->edi = block->edi;
    frame->ebp = block->ebp;
    frame->user_esp = block->esp;
    frame->eip = block->eip;
    frame->eflags = block->eflags;
    frame->cs = block->cs;
    frame->user_ss = block->ss;
    frame->ds = block->ds;
    frame->es = block->es;
    frame->fs = block->fs;
    frame->gs = block->gs;
}

/*
 * A block is where the kernel put it, or where the emulator found it, on the
 * emulator's own stack in the space that is loaded. The kernel reads and
 * writes it there, for neither can go while the thread is in this call.
 */
static W32HostBlock *block_at(uint32_t address)
{
    return (W32HostBlock *) (uintptr_t) address;
}

/* The frame starts the emulator, whatever it held: from @p block, on the stack below it. */
static void begin_emulator(TrapFrame *frame, uint32_t block)
{
    memset(frame, 0, sizeof(*frame));
    frame->gs = GDT_SELECTOR_USER_DATA;
    frame->fs = GDT_SELECTOR_THREAD_DATA;
    frame->es = GDT_SELECTOR_USER_DATA;
    frame->ds = GDT_SELECTOR_USER_DATA;
    frame->eip = W32HOST_BASE + image_header().entry;
    frame->cs = GDT_SELECTOR_USER_CODE;
    frame->eflags = THREAD_INITIAL_EFLAGS;
    frame->user_esp = block;
    frame->user_ss = GDT_SELECTOR_USER_DATA;
}

/*
 * The one way into a program that is no return to it: a new thread's first
 * frame, or a call's into the program (thread_enter_user), about to be returned
 * with, interrupts off and the kernel lock given up (engine_entry.S). The
 * program's registers go to the emulator, and the frame starts that. A frame
 * for virtual-8086 code or for a segment of the program's own table is a VM
 * host's run and stays the processor's.
 */
void engine_enter(TrapFrame *frame)
{
    const Thread *thread = thread_current();
    Emulated *own = emulated_of(thread);

    if (own == NULL || trap_frame_from_v86(frame) ||
        TRAP_FRAME_SELECTOR(frame->cs) != GDT_SELECTOR_USER_CODE) {
        return;
    }

    uint32_t depth = thread->user_call_depth;
    uint32_t below = depth == 0 ? own->area + W32HOST_OWN_AT : own->levels[depth - 1U].stack;
    uint32_t address = (below - (uint32_t) sizeof(W32HostBlock)) & ~(BLOCK_ALIGNMENT - 1U);

    if (address < own->area + W32HOST_STACK_AT + STACK_LEAST) {
        panic("the emulator's stack has no room for one more call into the program");
    }

    W32HostBlock *block = block_at(address);

    put_registers(block, frame);
    block->told = 0;
    if (depth == 0) {
        /* The control word it is to start with; the emulator is left an x87 of its own. */
        fpu_save((FpuState *) block->x87);
        block->told = W32HOST_TOLD_X87;
    }
    own->levels[depth].block = address;
    begin_emulator(frame, address);
}

/* What the page tables have there now, or 0. The program finds nothing of the emulator's there. */
static uint32_t page_flags(uint32_t address)
{
    uint32_t flags = 0;

    if (is_in_emulator(address) || !vm_lookup(process_space(), address, NULL, &flags) ||
        (flags & VmPagePresent) == 0) {
        return 0;
    }

    return flags;
}

/* Whether they allow now what a page fault says was refused. */
static bool is_open_now(uint32_t address, uint32_t error)
{
    uint32_t flags = page_flags(address);

    return (flags & VmPageUser) != 0 &&
           ((error & PAGE_FAULT_WRITE) == 0 || (flags & VmPageWritable) != 0);
}

/*
 * The program's fault, delivered as the processor's. A right that another
 * thread gave to a page since the engine asked is no fault at all: it asks
 * again. A page of the kernel's is none to the engine, but it is there, which
 * the processor would say. It marks what a fault leaves with the resume flag,
 * and the x87 it finds is the program's, for an exception's CONTEXT. Not
 * inlined: the calls that a program nests go through the same function as
 * faults do, and each would carry what this keeps.
 */
__attribute__((noinline)) static void serve_fault(TrapFrame *frame, W32HostBlock *block)
{
    FpuState dropped;

    if (block->vector == PAGE_FAULT_VECTOR) {
        if (is_open_now(block->address, block->error)) {
            block->told |= W32HOST_TOLD_PAGES;
            return;
        }
        if (page_flags(block->address) != 0) {
            frame->error_code |= PAGE_FAULT_PRESENT;
        }
    }
    if (block->vector != DEBUG_VECTOR) {
        frame->eflags |= CPU_EFLAGS_RESUME;
    }
    fpu_restore((const FpuState *) block->x87);
    __real_process_fault(frame, block->address);
    /* The emulator's own is as FNINIT leaves it, wherever it hears of the program's. */
    fpu_save(&dropped);
}

/*
 * Going on from a CONTEXT can load the x87, and what it holds then is the
 * program's. Not inlined, for the same reason as serve_fault().
 */
__attribute__((noinline)) static bool brings_x87(const TrapFrame *frame)
{
    uint32_t flags;

    return frame->eax == SYSCALL_SEH_CONTINUE &&
           process_copy_in(&flags, (const void *) (uintptr_t) frame->ecx, sizeof(flags)) &&
           (flags & CONTEXT_FLOATING_POINT) == CONTEXT_FLOATING_POINT;
}

static void serve_call(TrapFrame *frame, W32HostBlock *block)
{
    bool has_x87 = brings_x87(frame);

    __real_syscall_dispatch(frame);
    if (has_x87) {
        fpu_save((FpuState *) block->x87);
        block->told |= W32HOST_TOLD_X87;
    }
}

/*
 * What serves the program can call back into it, block and switch, and it can
 * end the thread, in which case nothing here goes on. So the emulator's frame
 * waits beside the thread, not on this stack, which the deepest calls that a
 * program may nest leave little of.
 */
static void serve_stopped(Emulated *own, TrapFrame *frame)
{
    Level *level = &own->levels[thread_current()->user_call_depth];
    W32HostBlock *block = block_at(frame->ecx);

    level->native = *frame;
    level->stack = frame->user_esp;
    level->block = frame->ecx;
    block->told = 0;
    if (block->vector != W32HOST_VECTOR_NONE) {
        take_registers(frame, block);
        frame->vector = block->vector;
        frame->error_code = block->error;
        if (block->vector == W32HOST_VECTOR_CALL) {
            serve_call(frame, block);
        } else {
            serve_fault(frame, block);
        }
        put_registers(block, frame);
        *frame = level->native;
    }
    if (own->changes_told != page_changes) {
        own->changes_told = page_changes;
        block->told |= W32HOST_TOLD_PAGES;
    }
}

/* As the page tables have it now. */
static uint32_t page_answer(uint32_t address)
{
    if (is_open_now(address, PAGE_FAULT_WRITE)) {
        return W32HOST_PAGE_WRITE;
    }

    return is_open_now(address, 0) ? W32HOST_PAGE_READ : W32HOST_PAGE_NONE;
}

/* On an emulated thread the processor's own INT 30h is the emulator's, never the program's. */
void __wrap_syscall_dispatch(TrapFrame *frame)
{
    Emulated *own = emulated_of(thread_current());

    if (own == NULL || !is_in_image(frame->eip)) {
        __real_syscall_dispatch(frame);
        return;
    }

    switch (frame->eax) {
    case W32HOST_CALL_STOPPED:
        serve_stopped(own, frame);
        return;

    case W32HOST_CALL_PAGE:
        frame->eax = page_answer(frame->ecx);
        return;

    default:
        process_abort("a call of W32HOST's that there is not");
    }
}

/*
 * The processor's own fault in the emulator. One at the program's memory is a
 * page that went between the engine's question and its access: another thread
 * took it, in the few instructions in between. The emulator begins again where
 * this level began, and has the engine say where the program is. Any other is a
 * mistake of ours, which no handler of the program's is to see.
 */
void __wrap_process_fault(TrapFrame *frame, uint32_t cr2)
{
    Emulated *own = emulated_of(thread_current());

    if (own == NULL || !is_in_image(frame->eip)) {
        __real_process_fault(frame, cr2);
        return;
    }
    if (frame->vector == PAGE_FAULT_VECTOR && !is_in_emulator(cr2)) {
        uint32_t address = own->levels[thread_current()->user_call_depth].block;

        block_at(address)->told = W32HOST_TOLD_LEFT | W32HOST_TOLD_PAGES;
        begin_emulator(frame, address);
        return;
    }

    serial_write("W32HOST: fault vector=");
    serial_write_dec(frame->vector);
    serial_write(" eip=");
    serial_write_hex8(frame->eip);
    serial_write(" cr2=");
    serial_write_hex8(cr2);
    serial_putc('\n');
    process_abort("in its emulator");
}
