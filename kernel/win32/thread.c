/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "thread.h"

#include "abi.h"
#include "console.h"
#include "cpu.h"
#include "frames.h"
#include "gdt.h"
#include "k32_image.h"
#include "kernel32.h"
#include "ldt_table.h"
#include "libk.h"
#include "net_client.h"
#include "object_pool.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "trap_return.h"
#include "tss.h"
#include "user_access.h"
#include "user_frame.h"
#include "user_startup.h"
#include "volume.h"
#include "wait_queue.h"
#include "waitable.h"

#ifdef CONFIG_GUI
#include "user32.h"
#endif

/*
 * Every thread of the boot, and the one running. The Win32 entry points that
 * set the last error are reached through the IAT with no context of their own
 * to carry (AVMCCS-A005). All-zero is a pool with every slot free, so the pool
 * needs no initialization and its TIDs carry on across programs.
 */
static ThreadPool thread_pool;
static Thread *current_thread;

/* One for each slot of the pool. */
static FpuThreadState *fpu_states;

/*
 * A critical section's state, which Windows 95 keeps out of the program's
 * structure: the structure only names the object (ADR-160). The object also
 * remembers where the structure was, so initializing a structure that names a
 * live section deletes that section only if it is this structure's own.
 */
typedef struct
{
    uint32_t owner_tid;
    uint32_t recursion;
    uint32_t address;
    WaitQueue waiters;
} Section;

#define SECTION_TYPE 1U

/*
 * The sections every process has made and not deleted, the C runtime's
 * locks among them: LIBCMT makes three at start and more as it needs them,
 * MSVCRT40 four, COMCTL32 one. A large program may hold hundreds, so past
 * those the boot has memory for, more is taken a part at a time and given
 * back (ADR-810), as far as a name can say.
 */
#define SECTIONS_AT_BOOT 512U
#define SECTIONS_PART 256U
#define SECTIONS_PARTS 125U
#define SECTIONS_MOST (SECTIONS_AT_BOOT + SECTIONS_PARTS * SECTIONS_PART)

/* A name's low bits are the slot plus one, so no name is 0; bit 31 makes it no TID. */
#define SECTION_NAME_SLOT_BITS 15U
#define SECTION_NAME_SLOT_MASK ((1U << SECTION_NAME_SLOT_BITS) - 1U)
#define SECTION_NAME_FLAG 0x80000000U

_Static_assert(SECTIONS_MOST < SECTION_NAME_SLOT_MASK, "every slot fits a name's low bits");
_Static_assert((OBJECT_POOL_GENERATION_MAX << SECTION_NAME_SLOT_BITS) < SECTION_NAME_FLAG,
               "a generation never reaches the flag");

static ObjectPool sections;
static ObjectPoolPart section_parts[SECTIONS_PARTS];

/*
 * A call queued to a thread (QueueUserAPC), which owns it by its TID. There
 * are as many as programs queue: past those the boot has memory for, more is
 * taken a part at a time and given back, as the sections' is.
 */
typedef struct ThreadCall
{
    struct ThreadCall *next;
    ObjectPoolRef ref;
    uint32_t routine;
    uint32_t argument;
} ThreadCall;

#define CALL_TYPE 1U
#define CALLS_AT_BOOT 128U
#define CALLS_PART 256U
#define CALLS_PARTS 128U
#define CALLS_MOST (CALLS_AT_BOOT + CALLS_PARTS * CALLS_PART)

static ObjectPool calls;
static ObjectPoolPart call_parts[CALLS_PARTS];

static Win32ThreadBlock *block_of(const Thread *thread)
{
    return (Win32ThreadBlock *) (uintptr_t) thread->tib;
}

/*
 * The stack's pages from @p low up to those it has, and under them the one to
 * be touched next, committed and open to nobody, as VirtualQuery shows it on
 * Windows 95 (Q125STK). There is none under the last.
 */
static bool give_stack(AddressSpace *space, Thread *thread, uint32_t low)
{
    if (address_space_commit(space, low, thread->stack_low - low, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk) {
        return false;
    }
    thread->stack_low = low;

    return low == thread->stack_base ||
           address_space_commit(space, low - VM_PAGE_SIZE, VM_PAGE_SIZE, PAGE_NOACCESS,
                                VmPageNoAccess | VmPageUser) == RegionsOk;
}

static bool reserve_stack(AddressSpace *space, uint32_t size, Thread *thread)
{
    uint32_t base;

    if (address_space_reserve(space, 0, size + 2U * THREAD_STACK_MARGIN, RegionReservation,
                              PAGE_NOACCESS, &base) != RegionsOk) {
        return false;
    }

    thread->stack_base = base + THREAD_STACK_MARGIN;
    thread->stack_size = size;
    thread->stack_low = thread->stack_base + size;
    if (!give_stack(space, thread, thread->stack_low - THREAD_STACK_FIRST)) {
        address_space_release(space, base);
        thread->stack_base = 0;
        return false;
    }

    return true;
}

bool thread_stack_fill(AddressSpace *space, Thread *thread)
{
    return give_stack(space, thread, thread->stack_base);
}

/*
 * What the thread block says of the stack's lower end: the page to be touched
 * next, under those that are there, or the end once there is none (Q125STK).
 */
static uint32_t stack_limit(const Thread *thread)
{
    return thread->stack_low > thread->stack_base ? thread->stack_low - VM_PAGE_SIZE
                                                  : thread->stack_base;
}

Thread *thread_of_stack(const Win32Process *process, uint32_t address)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->state != ThreadFree && thread->process == process && thread->stack_base != 0 &&
            address - thread->stack_base < thread->stack_size) {
            return thread;
        }
    }

    return NULL;
}

/*
 * A page that the program took away itself, or protected, lies above
 * stack_low: what it did to its own stack stays as it is.
 */
thread_stack_reach_t thread_stack_reach(Thread *thread, AddressSpace *space, uint32_t address)
{
    uint32_t page = address & ~(VM_PAGE_SIZE - 1U);

    if (thread == NULL || page < thread->stack_base || page >= thread->stack_low) {
        return ThreadStackElsewhere;
    }

    bool ends = page < thread->stack_base + THREAD_STACK_LAST;
    uint32_t limit_at = thread->tib + offsetof(Win32ThreadBlock, stack_low);
    uint32_t before = stack_limit(thread);
    uint32_t limit;

    if (!give_stack(space, thread, ends ? thread->stack_base : page)) {
        return ThreadStackElsewhere;
    }
    /* A program that runs on a stack of its own making has named that one in the block. */
    if (user_copy_from(&space->vm, &limit, limit_at, sizeof(limit)) && limit == before) {
        limit = stack_limit(thread);
        (void) user_copy_to(&space->vm, limit_at, &limit, sizeof(limit));
    }

    return ends ? ThreadStackEnds : ThreadStackGiven;
}

/*
 * The area is reserved by the first thread that needs a block in it and stays
 * until the space goes; each thread commits the first page nobody holds.
 */
static bool commit_block(AddressSpace *space, Thread *thread)
{
    uint32_t area;

    if (regions_lookup(&space->regions, THREAD_TIB_AREA_BASE) == NULL &&
        address_space_reserve(space, THREAD_TIB_AREA_BASE, THREAD_TIB_AREA_SIZE, RegionReservation,
                              PAGE_READWRITE, &area) != RegionsOk) {
        return false;
    }

    for (uint32_t page = THREAD_TIB_AREA_BASE; page < VM_SHARED_BASE; page += VM_PAGE_SIZE) {
        PhysRange range = {page, VM_PAGE_SIZE};

        if (regions_is_committed(&space->regions, range)) {
            continue;
        }

        if (address_space_commit(space, page, VM_PAGE_SIZE, PAGE_READWRITE,
                                 VmPageWritable | VmPageUser) != RegionsOk) {
            return false;
        }

        thread->tib = page;

        return true;
    }

    return false;
}

/*
 * 0xFFFFFFFF is the end of the x86 structured exception handling chain. A
 * thread whose FS:[0] started at zero would send the first handler walking
 * from a null pointer instead of stopping.
 */
static void fill_block(Thread *thread)
{
    Win32ThreadBlock *block = block_of(thread);

    block->exception_list = 0xFFFFFFFFU;
    block->stack_high = thread->stack_base + thread->stack_size;
    block->stack_low = stack_limit(thread);
    block->last_error = ERROR_SUCCESS;
}

/*
 * A kernel stack is filled with this when it is mapped, so that how deep its
 * thread reached can be read when it goes: the window system keeps its
 * regions on these stacks, and their size is chosen against the deepest use
 * seen (ADR-076).
 */
#define KERNEL_STACK_UNTOUCHED 0x5C5C5C5CU

static uint32_t kernel_stack_deepest;

static void mark_kernel_stack(const KernelStack *stack)
{
    for (uint32_t *word = (uint32_t *) (uintptr_t) stack->base;
         word < (uint32_t *) (uintptr_t) stack->top; word++) {
        *word = KERNEL_STACK_UNTOUCHED;
    }
}

static void note_kernel_stack(const KernelStack *stack)
{
    const uint32_t *word = (const uint32_t *) (uintptr_t) stack->base;

    while (word < (const uint32_t *) (uintptr_t) stack->top && *word == KERNEL_STACK_UNTOUCHED) {
        word++;
    }

    uint32_t used = stack->top - (uint32_t) (uintptr_t) word;

    if (used > kernel_stack_deepest) {
        kernel_stack_deepest = used;
    }
}

uint32_t thread_kernel_stack_deepest(void)
{
    return kernel_stack_deepest;
}

thread_error_t thread_create(Win32Process *process, AddressSpace *space, uint32_t stack_size,
                             Thread **thread_out)
{
    Thread *thread;

    if (thread_pool_alloc(&thread_pool, process, &thread) != ThreadPoolOk) {
        return ThreadNoSlot;
    }

    uint32_t slot = thread_pool_slot(&thread_pool, thread);

    if (kernel_stack_map(paging_kernel_space(), slot, &thread->kernel_stack) != KernelStackOk) {
        thread_pool_free(&thread_pool, thread);
        return ThreadNoMemory;
    }
    mark_kernel_stack(&thread->kernel_stack);
    thread->fpu = &fpu_states[slot];

    if (!reserve_stack(space, stack_size, thread) || !commit_block(space, thread)) {
        thread_destroy(space, thread);
        return ThreadNoMemory;
    }

    fill_block(thread);
    *thread_out = thread;

    return ThreadOk;
}

static void release_waited_object(Thread *thread)
{
    if (thread->wait.object != NULL) {
        shared_objects_release(shared_objects_machine(), thread->wait.object);
        thread->wait.object = NULL;
    }
    if (thread->wait.console != NULL) {
        console_release(thread->wait.console);
        thread->wait.console = NULL;
    }
    if (thread->wait.many != NULL) {
        thread->wait.many_release(thread->wait.many);
        thread->wait.many = NULL;
        thread->wait.many_release = NULL;
    }
}

/* The calls nobody will make any more. */
static void release_calls(Thread *thread)
{
    (void) object_pool_release_owner(&calls, thread->tid, NULL, NULL);
    thread->calls = NULL;
    thread->last_call = NULL;
}

/*
 * What a thread holds of the machine's in the middle of a call: its place on
 * any queue, the object it waited on, the calls queued to it, and what the
 * call had taken. Each is given back once, so a thread released already gives
 * back nothing more.
 */
static void release_holdings(Thread *thread)
{
    scheduler_lock_drop(thread);
    wait_queue_leave(thread);
    release_waited_object(thread);
    release_calls(thread);
#ifdef CONFIG_GUI
    user32_thread_ended(thread->tid);
#endif
    if (thread->wait.volume_slot != NULL) {
        volume_slot_abandon(thread->wait.volume_slot);
        thread->wait.volume_slot = NULL;
    }
    if (thread->wait.network_room != 0) {
        net_client_abandon_room(thread->wait.network_room);
        thread->wait.network_room = 0;
    }
    if (thread->wait.profile_lock) {
        thread->wait.profile_lock = false;
        k32_profile_abandon();
    }
    if (thread->wait.mapping != NULL) {
        shared_objects_release(shared_objects_machine(), thread->wait.mapping);
        thread->wait.mapping = NULL;
    }
    if (thread->wait.load_set != NULL) {
        kernel32_load_set_abandon(thread->wait.load_set);
        thread->wait.load_set = NULL;
    }
    if (thread->wait.file_copy != NULL) {
        kernel32_file_copy_abandon(thread->wait.file_copy);
        thread->wait.file_copy = NULL;
    }
    thread->wait.drive_files = NULL;
}

/*
 * Everything a thread holds but its slot: that, its block, its stack and its
 * kernel stack. The stack of a thread that TerminateThread ended stays until
 * its process ends, as on Windows 95 (Q113THR stk; after its last handle is
 * closed too, PROVISIONAL): what the thread had lent of it may still be in use.
 */
static void release_resources(AddressSpace *space, Thread *thread)
{
    release_holdings(thread);

    if (thread == current_thread) {
        current_thread = NULL;
        gdt_set_thread_data(0, 0);
    }

    if (thread->tib != 0) {
        address_space_decommit(space, thread->tib, VM_PAGE_SIZE);
        thread->tib = 0;
    }

    if (thread->stack_base != 0) {
        if (!thread->condemned) {
            address_space_release(space, thread->stack_base - THREAD_STACK_MARGIN);
        }
        thread->stack_base = 0;
    }

    if (thread->kernel_stack.top != 0) {
        note_kernel_stack(&thread->kernel_stack);
        kernel_stack_unmap(paging_kernel_space(), thread_pool_slot(&thread_pool, thread));
        thread->kernel_stack.top = 0;
        thread->kernel_stack.base = 0;
    }
}

void thread_destroy(AddressSpace *space, Thread *thread)
{
    /*
     * A process that stalled is reaped with its threads still waiting, on
     * each other among others, so neither side of a wait may outlive the
     * slot it points into.
     */
    release_resources(space, thread);
    while (wait_queue_pop(&thread->ended) != NULL) {
    }

    thread_pool_free(&thread_pool, thread);
}

static void release_sections(const Win32Process *process);

void thread_destroy_process(Win32Process *process, AddressSpace *space)
{
    /*
     * A thread a handle still names, in another process's table, keeps its
     * slot: its code and its end are still asked about. It goes with the last
     * handle (thread_drop_handle).
     */
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->state == ThreadFree || thread->process != process) {
            continue;
        }
        if (thread->handle_refs != 0) {
            release_resources(space, thread);
            thread->state = ThreadTerminated;
            thread->reclaimable = true;
            continue;
        }
        thread_destroy(space, thread);
    }

    /* After the threads, which may still be on the queues. */
    release_sections(process);
}

void thread_end_with(Thread *thread, uint32_t exit_code)
{
    Thread *waiter;

    k32_mutexes_abandon(thread->tid);
    thread->exit_code = exit_code;
    while ((waiter = wait_queue_pop(&thread->ended)) != NULL) {
        scheduler_wake(waiter, exit_code);
    }
}

/*
 * Every thread stops before any waiter wakes: a waiter that is itself one of
 * the threads stopping must be off its queue by then, never woken. What is
 * left waiting belongs to other processes. A thread stopped this way ends
 * with 0xFFFFFFFF, as Q54PROC's terminated child's did.
 */
void thread_stop_others(const Win32Process *process, const Thread *keep)
{
    bool stopped[THREAD_POOL_SIZE] = {false};

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->process != process || thread == keep || thread->state == ThreadFree ||
            thread->state == ThreadTerminated) {
            continue;
        }

        scheduler_remove(thread);
        scheduler_lock_drop(thread);
        wait_queue_leave(thread);
        thread->state = ThreadTerminated;
        stopped[i] = true;
    }

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        if (stopped[i]) {
#ifdef CONFIG_GUI
            user32_thread_ended(thread_pool.threads[i].tid);
#endif
            thread_end_with(&thread_pool.threads[i], PROCESS_ABNORMAL_EXIT_CODE);
        }
    }
}

/*
 * While the running thread holds the kernel lock this one is new, ready,
 * blocked, or waiting for the lock, never in the middle of a change
 * (ADR-413). What it was doing is on its kernel stack, which nothing goes
 * back to once what others hold of it is let go, so it starts again at the
 * top.
 */
void thread_condemn(Thread *thread, uint32_t exit_code, void (*end)(void))
{
    scheduler_remove(thread);
    release_holdings(thread);

    memset(&thread->context, 0, sizeof(thread->context));
    /* Below the top, where a call would have left its return address. */
    thread->context.esp = thread->kernel_stack.top - sizeof(uint32_t);
    thread->context.eip = (uint32_t) (uintptr_t) end;
    thread->user_call_depth = 0;
    thread->serving = NULL;
#ifdef CONFIG_VM86
    thread->vm86_run = NULL;
#endif
    thread->suspend_count = 0;
    thread->wait.kind = ThreadWaitNone;
    thread->wait.has_deadline = false;
    thread->wait.alertable = false;
    thread->exit_code = exit_code;
    thread->condemned = true;

    uint32_t flags = cpu_interrupts_save();

    thread->state = ThreadReady;
    scheduler_add(thread);

    cpu_interrupts_restore(flags);
}

bool thread_any_of(const Win32Process *process)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        const Thread *thread = &thread_pool.threads[i];

        if (thread->state != ThreadFree && thread->process == process) {
            return true;
        }
    }

    return false;
}

/*
 * How far below the caller's stack pointer a call into the program builds its
 * frame: past the few words context_switch pushes on its way there.
 */
#define USER_CALL_STACK_MARGIN 256U

/*
 * The least a call into the program leaves for the gate entries it may make,
 * and, inside them, an interrupt's frame and a switch (ADR-352).
 */
#define USER_CALL_STACK_RESERVE 4096U

static void build_user_frame(TrapFrame *frame, uint32_t eip, uint32_t user_esp)
{
    memset(frame, 0, sizeof(*frame));
    frame->gs = GDT_SELECTOR_USER_DATA;
    frame->fs = GDT_SELECTOR_THREAD_DATA;
    frame->es = GDT_SELECTOR_USER_DATA;
    frame->ds = GDT_SELECTOR_USER_DATA;
    frame->eip = eip;
    frame->cs = GDT_SELECTOR_USER_CODE;
    frame->eflags = THREAD_INITIAL_EFLAGS;
    frame->user_esp = user_esp;
    frame->user_ss = GDT_SELECTOR_USER_DATA;
}

TrapFrame *thread_set_entry(Thread *thread, uint32_t eip, uint32_t user_esp)
{
    TrapFrame *frame = (TrapFrame *) (uintptr_t) (thread->kernel_stack.top - sizeof(TrapFrame));

    build_user_frame(frame, eip, user_esp);

    memset(&thread->context, 0, sizeof(thread->context));
    thread->context.esp = (uint32_t) (uintptr_t) frame;
    thread->context.eip = (uint32_t) (uintptr_t) trap_return;
    thread->frame = frame;

    return frame;
}

bool thread_enter_user(TrapFrame *frame, uint32_t frame_size, uint32_t *result_out)
{
    Thread *thread = current_thread;

    if (thread == NULL) {
        panic("a call into the program was made with no thread running");
    }

    /* A suspended thread runs none of the program's code, a call of the kernel's into it either. */
    thread_wait_while_suspended();

    /*
     * The frame goes where the CPU would put the next entry's, right below the
     * stack the TSS is about to name, exactly as a new thread's frame sits
     * below the top of its kernel stack. It lies below the live stack, where
     * an interrupt's own frame would land, so it is built with interrupts off
     * and the kernel lock given up first (ADR-352): the call's return enters
     * the kernel, and takes the lock again, like any entry. Whether the
     * processor can return with it is decided here too, interrupts off, since
     * another thread may have changed the process's table until now (ADR-353).
     */
    uint32_t flags = cpu_interrupts_save();
    uint32_t kernel_stack = (cpu_stack_pointer() - USER_CALL_STACK_MARGIN) & ~3U;

    if (thread->user_call_depth == THREAD_USER_CALL_DEPTH ||
        kernel_stack < thread->kernel_stack.base + USER_CALL_STACK_RESERVE ||
        !user_frame_returnable(frame, NULL)) {
        cpu_interrupts_restore(flags);
        return false;
    }

    scheduler_serve_pending();
    scheduler_lock_leave();

    ThreadUserCall *call = &thread->user_calls[thread->user_call_depth];
    TrapFrame *entry = (TrapFrame *) (uintptr_t) (kernel_stack - frame_size);
    KernelContext enter;

    memcpy(entry, frame, frame_size);
    memset(&enter, 0, sizeof(enter));
    enter.esp = (uint32_t) (uintptr_t) entry;
    enter.eip = (uint32_t) (uintptr_t) trap_return;

    call->entry_stack = kernel_stack;
    thread->user_call_depth++;
    tss_set_kernel_stack(kernel_stack);

    context_switch(&call->resume, &enter);

    if (!scheduler_lock_owned()) {
        panic("a call into the program came back without the kernel lock");
    }
    tss_set_kernel_stack(thread_entry_stack());
    *result_out = call->result;

    cpu_interrupts_restore(flags);

    return true;
}

bool thread_call_user(uint32_t eip, uint32_t user_esp, uint32_t *result_out)
{
    TrapFrame frame;

    build_user_frame(&frame, eip, user_esp);

    return thread_enter_user(&frame, sizeof(frame), result_out);
}

uint32_t thread_entry_stack(void)
{
    if (current_thread == NULL) {
        return 0;
    }

    if (current_thread->user_call_depth != 0) {
        return current_thread->user_calls[current_thread->user_call_depth - 1].entry_stack;
    }

    return current_thread->kernel_stack.top;
}

bool thread_in_user_call(void)
{
    return current_thread != NULL && current_thread->user_call_depth != 0;
}

__attribute__((noreturn)) void thread_return_from_user(uint32_t result)
{
    if (!thread_in_user_call()) {
        panic("a call into the program returned that was never made");
    }

    /* Back to the call's continuation, which expects interrupts off as it left them. */
    cpu_disable_interrupts();

    ThreadUserCall *call = &current_thread->user_calls[--current_thread->user_call_depth];
    KernelContext abandoned;

    call->result = result;
    context_switch(&abandoned, &call->resume);

    panic("an abandoned gate entry was resumed");
}

void thread_set_start(Thread *thread, uint32_t start, uint32_t argument)
{
    TrapFrame *frame = thread_set_entry(thread, k32_image_user_code_address(USER_STARTUP_THREAD),
                                        thread->stack_base + thread->stack_size);

    frame->ebx = start;
    frame->esi = argument;
}

void thread_run(Thread *thread)
{
    scheduler_enter(thread);
}

__attribute__((noreturn)) void thread_exit(void)
{
    if (current_thread == NULL || current_thread->state != ThreadRunning) {
        panic("thread_exit called with no thread running");
    }

#ifdef CONFIG_GUI
    user32_thread_ended(current_thread->tid);
#endif
    /*
     * Ended and switched away from in one step: an interrupt in between would
     * switch it away as a thread still running, and queue it again (ADR-353).
     */
    cpu_disable_interrupts();
    current_thread->state = ThreadTerminated;
    scheduler_leave();

    panic("a terminated thread was resumed");
}

__attribute__((noreturn)) void thread_return(uint32_t exit_code)
{
    if (current_thread == NULL) {
        panic("a thread returned with no thread running");
    }

    current_thread->exit_code = exit_code;
    current_thread->returned = true;
    k32_mutexes_abandon(current_thread->tid);

    Thread *waiter;

    while ((waiter = wait_queue_pop(&current_thread->ended)) != NULL) {
        scheduler_wake(waiter, exit_code);
    }

    thread_exit();
}

bool thread_others_live(const Win32Process *process, const Thread *thread)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        const Thread *other = &thread_pool.threads[i];

        if (other != thread && other->process == process && other->state != ThreadFree &&
            other->state != ThreadTerminated) {
            return true;
        }
    }

    return false;
}

uint32_t thread_count_of(const Win32Process *process)
{
    uint32_t count = 0;

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        const Thread *thread = &thread_pool.threads[i];

        if (thread->process == process && thread->state != ThreadFree &&
            thread->state != ThreadTerminated) {
            count++;
        }
    }

    return count;
}

bool thread_wait_for_end(Thread *target, uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(&target->ended, current_thread);
    wait->kind = ThreadWaitThread;
    wait->target = target->tid;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    return !wait->timed_out;
}

bool thread_wait_for_process(WaitQueue *ended, uint32_t pid, uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(ended, current_thread);
    wait->kind = ThreadWaitProcess;
    wait->target = pid;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    return !wait->timed_out;
}

bool thread_wait_for_object(void *object, WaitQueue *queue, uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    shared_objects_hold(object);
    wait->object = object;
    wait_queue_push(queue, current_thread);
    wait->kind = ThreadWaitObject;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    release_waited_object(current_thread);

    return !wait->timed_out;
}

bool thread_wait_for_console(Console *console, uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    console_hold(console);
    wait->console = console;
    wait_queue_push(&console->readers, current_thread);
    wait->kind = ThreadWaitConsole;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    release_waited_object(current_thread);

    return !wait->timed_out;
}

bool thread_wait_for_many(WaitBlock *blocks, WaitQueue *const *queues, uint32_t count, bool all,
                          uint32_t ticks, void *many, void (*many_release)(void *many))
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push_many(current_thread, blocks, queues, count);
    wait->many = many;
    wait->many_release = many_release;
    wait->all = all;
    wait->kind = ThreadWaitMany;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    /* What it holds goes back with the wait's own end, not here. */
    wait->many = NULL;
    wait->many_release = NULL;
    wait->all = false;

    return !wait->timed_out;
}

void thread_wait_for_log(WaitQueue *readers)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(readers, current_thread);
    wait->kind = ThreadWaitLog;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = false;
    scheduler_block();
}

void thread_wait_for_ends(WaitQueue *waiters)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(waiters, current_thread);
    wait->kind = ThreadWaitEnds;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = false;
    scheduler_block();
}

void thread_wait_for_component(WaitQueue *waiting)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(waiting, current_thread);
    wait->kind = ThreadWaitComponent;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = false;
    scheduler_block();
}

bool thread_wait_for_component_timed(WaitQueue *waiting, uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(waiting, current_thread);
    wait->kind = ThreadWaitComponent;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = true;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    return wait->timed_out;
}

uint32_t thread_wait_for_reply(WaitQueue *callers)
{
    ThreadWait *wait = &current_thread->wait;

    if (callers != NULL) {
        wait_queue_push(callers, current_thread);
    }
    wait->kind = ThreadWaitComponent;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = false;
    scheduler_block();

    return wait->result;
}

bool thread_wait_for_network(WaitQueue *queue, uint32_t target, uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(queue, current_thread);
    wait->kind = ThreadWaitNetwork;
    wait->target = target;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();

    return !wait->timed_out;
}

void thread_sleep(uint32_t ticks)
{
    ThreadWait *wait = &current_thread->wait;

    wait->kind = ThreadWaitSleep;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = ticks != THREAD_NO_DEADLINE;
    wait->deadline = scheduler_ticks() + ticks;
    scheduler_block();
}

bool thread_fpu_boot(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, THREAD_POOL_SIZE * sizeof(FpuThreadState),
                                    PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    fpu_states = phys_to_virt(range.base);

    return true;
}

/* A pool's first @p count objects, from the boot's memory. */
static bool pool_boot(PhysAllocator *allocator, ObjectPool *pool, size_t object_size,
                      uint32_t count)
{
    PhysRange slots;
    PhysRange storage;

    if (phys_allocate_aligned_range(allocator, count * sizeof(ObjectPoolSlot), PHYS_FRAME_SIZE,
                                    &slots) != PhysOk ||
        phys_allocate_aligned_range(allocator, count * object_size, PHYS_FRAME_SIZE, &storage) !=
            PhysOk) {
        return false;
    }

    object_pool_init(pool, phys_to_virt(slots.base), phys_to_virt(storage.base), object_size,
                     count);

    return true;
}

bool thread_sections_boot(PhysAllocator *allocator)
{
    if (!pool_boot(allocator, &sections, sizeof(Section), SECTIONS_AT_BOOT)) {
        return false;
    }
    object_pool_grow_by(&sections, section_parts, SECTIONS_PART, SECTIONS_MOST, frame_table_room,
                        allocator);

    return true;
}

bool thread_calls_boot(PhysAllocator *allocator)
{
    if (!pool_boot(allocator, &calls, sizeof(ThreadCall), CALLS_AT_BOOT)) {
        return false;
    }
    object_pool_grow_by(&calls, call_parts, CALLS_PART, CALLS_MOST, frame_table_room, allocator);

    return true;
}

bool thread_call_queue(Thread *thread, uint32_t routine, uint32_t argument)
{
    ObjectPoolRef ref;
    ThreadCall *call = object_pool_alloc(&calls, CALL_TYPE, thread->tid, &ref);

    if (call == NULL) {
        return false;
    }

    *call = (ThreadCall) {NULL, ref, routine, argument};
    if (thread->calls == NULL) {
        thread->calls = call;
    } else {
        thread->last_call->next = call;
    }
    thread->last_call = call;

    if (thread->state == ThreadBlocked && thread->wait.alertable) {
        scheduler_wake(thread, THREAD_CALLED);
    }

    return true;
}

bool thread_call_take(uint32_t *routine_out, uint32_t *argument_out)
{
    ThreadCall *call = current_thread->calls;

    if (call == NULL) {
        return false;
    }

    *routine_out = call->routine;
    *argument_out = call->argument;
    current_thread->calls = call->next;
    object_pool_free(&calls, call->ref);

    return true;
}

void thread_set_alertable(bool alertable)
{
    current_thread->wait.alertable = alertable;
}

uint32_t thread_calls_live(void)
{
    return object_pool_live(&calls);
}

static uint32_t current_pid(void)
{
    return process_id(current_thread->process);
}

static uint32_t section_name(ObjectPoolRef ref)
{
    return SECTION_NAME_FLAG | (ref.generation << SECTION_NAME_SLOT_BITS) | (ref.index + 1);
}

/*
 * The name comes back from the program's memory, so it is trusted for
 * nothing: the pool proves the slot, the generation, the type and that the
 * section is this process's before it is used.
 */
static Section *find_section(uint32_t name, ObjectPoolRef *ref_out)
{
    uint32_t slot = name & SECTION_NAME_SLOT_MASK;

    if ((name & SECTION_NAME_FLAG) == 0 || slot == 0) {
        return NULL;
    }

    ref_out->index = slot - 1;
    ref_out->generation = (name & ~SECTION_NAME_FLAG) >> SECTION_NAME_SLOT_BITS;

    return object_pool_find(&sections, *ref_out, SECTION_TYPE, current_pid());
}

uint32_t thread_section_create(uint32_t address)
{
    ObjectPoolRef ref;
    Section *section = object_pool_alloc(&sections, SECTION_TYPE, current_pid(), &ref);

    if (section == NULL) {
        return 0;
    }

    section->owner_tid = 0;
    section->recursion = 0;
    section->address = address;
    wait_queue_init(&section->waiters);

    return section_name(ref);
}

bool thread_section_is(uint32_t name, uint32_t address)
{
    ObjectPoolRef ref;
    const Section *section = find_section(name, &ref);

    return section != NULL && section->address == address;
}

/*
 * A section threads still wait on is left as it is: they are handed it as
 * before, since deleting it under them is the program's error and a stranded
 * waiter would never run again. The reap gives it back.
 */
bool thread_section_delete(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL) {
        return false;
    }

    if (wait_queue_count(&section->waiters) == 0) {
        object_pool_free(&sections, ref);
    }

    return true;
}

/*
 * A thread that has to wait is handed the section by the leave that frees
 * it, and finds itself the owner when it runs again, so the order is fair
 * and a woken waiter never has to try again.
 */
bool thread_section_enter(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);
    uint32_t tid = current_thread->tid;

    if (section == NULL) {
        return false;
    }

    if (section->owner_tid == 0) {
        section->owner_tid = tid;
        section->recursion = 1;
    } else if (section->owner_tid == tid) {
        section->recursion++;
    } else {
        ThreadWait *wait = &current_thread->wait;

        wait_queue_push(&section->waiters, current_thread);
        wait->kind = ThreadWaitSection;
        wait->target = name;
        wait->has_deadline = false;
        scheduler_block();
    }

    return true;
}

/* A thread that does not own the section changes nothing. */
void thread_section_leave(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL || section->owner_tid != current_thread->tid || section->recursion == 0) {
        return;
    }

    if (--section->recursion != 0) {
        return;
    }

    Thread *next = wait_queue_pop(&section->waiters);

    section->owner_tid = next != NULL ? next->tid : 0;
    section->recursion = next != NULL ? 1 : 0;

    if (next != NULL) {
        scheduler_wake(next, 0);
    }
}

uint32_t thread_sections_live(void)
{
    return object_pool_live(&sections);
}

static void release_sections(const Win32Process *process)
{
    (void) object_pool_release_owner(&sections, process_id(process), NULL, NULL);
}

static bool waits_with_deadline(const Thread *thread)
{
    return thread->state == ThreadBlocked && thread->wait.has_deadline;
}

bool thread_any_deadline(void)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        if (waits_with_deadline(&thread_pool.threads[i])) {
            return true;
        }
    }

    return false;
}

bool thread_any_waits_for_network(void)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        const Thread *thread = &thread_pool.threads[i];

        if (thread->state == ThreadBlocked && thread->wait.kind == ThreadWaitNetwork) {
            return true;
        }
    }

    return false;
}

/* Compared as a difference, so a count that wraps between the two still orders them. */
void thread_expire_deadlines(uint32_t now, Deadlines *remaining)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (!waits_with_deadline(thread)) {
            continue;
        }
        if ((int32_t) (now - thread->wait.deadline) >= 0) {
            scheduler_time_out(thread);
        } else {
            deadlines_note(remaining, thread->wait.deadline);
        }
    }
}

static bool reclaimable_now(const Thread *thread)
{
    return thread->reclaimable && thread->handle_refs == 0 && thread->state == ThreadTerminated &&
           thread != current_thread;
}

void thread_drop_handle(Thread *thread)
{
    if (thread->handle_refs == 0) {
        panic("a thread handle was closed that held no reference");
    }

    thread->handle_refs--;

    if (reclaimable_now(thread)) {
        Win32Process *owner = thread->process;

        thread_destroy(process_address_space_of(owner), thread);
        process_thread_gone(owner);
    }
}

void thread_clear_tls_slot(const Win32Process *process, uint32_t slot)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->state != ThreadFree && thread->process == process) {
            thread->tls[slot] = 0;
        }
    }
}

void thread_reclaim_ended(const Win32Process *process, AddressSpace *space)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->process == process && reclaimable_now(thread)) {
            thread_destroy(space, thread);
        }
    }
}

/*
 * The private wait (0xF008) is for a sibling only. WaitForSingleObject may
 * wait for a thread of another process, which every end of that thread wakes
 * (thread_return, thread_end_with). What the sibling returned comes back in
 * the waiter's own wait record, not from the sibling's slot.
 */
uint32_t thread_wait(uint32_t tid)
{
    Thread *current = current_thread;
    Thread *target = thread_find(tid);

    if (current == NULL || target == NULL || target == current ||
        target->process != current->process) {
        return THREAD_WAIT_FAILED;
    }

    if (target->state == ThreadTerminated) {
        return target->returned ? target->exit_code : THREAD_WAIT_FAILED;
    }

    wait_queue_push(&target->ended, current);
    current->wait.kind = ThreadWaitThread;
    current->wait.target = tid;
    current->wait.has_deadline = false;
    scheduler_block();

    return current->wait.result;
}

void thread_wait_while_suspended(void)
{
    Thread *thread = current_thread;

    while (thread->suspend_count != 0) {
        thread->wait.kind = ThreadWaitSuspended;
        thread->wait.has_deadline = false;
        scheduler_block();
    }
}

void thread_park(void)
{
    if (current_thread == NULL || current_thread->state != ThreadRunning) {
        panic("thread_park called with no thread running");
    }

    /* Parked and switched away from in one step, as a thread that ends is. */
    uint32_t flags = cpu_interrupts_save();

    current_thread->state = ThreadParked;
    scheduler_leave();

    cpu_interrupts_restore(flags);
}

void thread_make_current(Thread *thread)
{
    current_thread = thread;

    /* PRABI-1 section 5: never back to ring 3 on another thread's kernel stack. */
    tss_set_kernel_stack(thread_entry_stack());
    /* Ring 3 reaches only the ports its own process was given (ADR-193). */
    if (thread->process != NULL) {
        tss_set_io_ports(process_id(thread->process), process_io_ports(thread->process));
    } else {
        tss_set_io_ports(0, NULL);
    }

    gdt_set_thread_data(thread->tib, sizeof(Win32ThreadBlock));
    gdt_load_thread_selector();

    /* Its process's own table or none, so no other process's selectors resolve (ADR-267). */
    ldt_table_load(thread->process != NULL ? process_ldt(thread->process) : NULL);
}

Thread *thread_current(void)
{
    return current_thread;
}

Thread *thread_find(uint32_t tid)
{
    return thread_pool_find(&thread_pool, tid);
}

/*
 * Written through the block's own address rather than through FS. The
 * selector and the address describe the same bytes, and a kernel that reached
 * its own state through a segment register would be trusting the descriptor it
 * just built.
 */
void thread_set_last_error(uint32_t code)
{
    if (current_thread == NULL) {
        panic("a last error was set with no thread running");
    }

    block_of(current_thread)->last_error = code;
}

uint32_t thread_last_error(void)
{
    if (current_thread == NULL) {
        panic("the last error was read with no thread running");
    }

    return block_of(current_thread)->last_error;
}

uint32_t thread_block_address(void)
{
    return current_thread != NULL ? current_thread->tib : 0;
}
