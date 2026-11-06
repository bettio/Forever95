/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "thread.h"

#include "abi.h"
#include "cpu.h"
#include "gdt.h"
#include "k32_image.h"
#include "libk.h"
#include "object_pool.h"
#include "paging.h"
#include "panic.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "trap_return.h"
#include "tss.h"
#include "user_startup.h"
#include "wait_queue.h"

/*
 * Every thread of the boot, and the one running. The Win32 entry points that
 * set the last error are reached through the IAT with no context of their own
 * to carry (AVMCCS-A005). All-zero is a pool with every slot free, so the pool
 * needs no initialization and its TIDs carry on across programs.
 */
static ThreadPool thread_pool;
static Thread *current_thread;

/* Counts the waits made on a critical section, which are served in this order. */
/*
 * A critical section's waiters, while it has any (ADR-067). Every queue that
 * exists has a waiter or belongs to a process that stopped with threads on
 * it, which its reap gives back, so there can never be more queues than
 * threads.
 */
typedef struct
{
    WaitQueue waiters;
} SectionQueue;

#define SECTION_QUEUE_TYPE 1U

/* Nonzero, so a section nobody waited on holds no name. */
#define SECTION_NAME_SLOT_BITS 8U
#define SECTION_NAME_SLOT_MASK ((1U << SECTION_NAME_SLOT_BITS) - 1U)

_Static_assert(THREAD_POOL_SIZE < SECTION_NAME_SLOT_MASK, "every slot fits a name's low bits");

static ObjectPool section_queues;
static ObjectPoolSlot section_queue_slots[THREAD_POOL_SIZE];
static SectionQueue section_queue_storage[THREAD_POOL_SIZE];
static bool section_queues_ready;

static Win32ThreadBlock *block_of(const Thread *thread)
{
    return (Win32ThreadBlock *) (uintptr_t) thread->tib;
}

static bool reserve_stack(AddressSpace *space, uint32_t size, Thread *thread)
{
    uint32_t base;

    if (address_space_reserve(space, 0, size, RegionReservation, PAGE_READWRITE, &base) !=
        RegionsOk) {
        return false;
    }

    if (address_space_commit(space, base, size, PAGE_READWRITE, VmPageWritable | VmPageUser) !=
        RegionsOk) {
        address_space_release(space, base);
        return false;
    }

    thread->stack_base = base;
    thread->stack_size = size;

    return true;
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
    block->stack_low = thread->stack_base;
    block->last_error = ERROR_SUCCESS;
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
}

void thread_destroy(AddressSpace *space, Thread *thread)
{
    /*
     * A process that stalled is reaped with its threads still waiting, on
     * each other among others, so neither side of a wait may outlive the
     * slot it points into.
     */
    wait_queue_leave(thread);
    release_waited_object(thread);
    while (wait_queue_pop(&thread->ended) != NULL) {
    }

    if (thread == current_thread) {
        current_thread = NULL;
        gdt_set_thread_data(0, 0);
    }

    if (thread->tib != 0) {
        address_space_decommit(space, thread->tib, VM_PAGE_SIZE);
    }

    if (thread->stack_base != 0) {
        address_space_release(space, thread->stack_base);
    }

    if (thread->kernel_stack.top != 0) {
        kernel_stack_unmap(paging_kernel_space(), thread_pool_slot(&thread_pool, thread));
    }

    thread_pool_free(&thread_pool, thread);
}

static void release_section_queues(const Win32Process *process);

void thread_destroy_process(Win32Process *process, AddressSpace *space)
{

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->state != ThreadFree && thread->process == process) {
            thread_destroy(space, thread);
        }
    }

    /* After the threads, which may still be on the queues. */
    release_section_queues(process);
}

void thread_stop_others(const Win32Process *process, const Thread *keep)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (thread->process != process || thread == keep || thread->state == ThreadFree ||
            thread->state == ThreadTerminated) {
            continue;
        }

        scheduler_remove(thread);
        wait_queue_leave(thread);
        thread->state = ThreadTerminated;
    }
}

/*
 * How far below the caller's stack pointer a call into the program builds its
 * frame: past the few words context_switch pushes on its way there.
 */
#define USER_CALL_STACK_MARGIN 256U

/* The least a call into the program leaves for the gate entries it may make. */
#define USER_CALL_STACK_RESERVE 2048U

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

bool thread_call_user(uint32_t eip, uint32_t user_esp, uint32_t *result_out)
{
    Thread *thread = current_thread;

    if (thread == NULL) {
        panic("a call into the program was made with no thread running");
    }

    /*
     * The frame goes where the CPU would put the next entry's, right below the
     * stack the TSS is about to name, exactly as a new thread's frame sits
     * below the top of its kernel stack.
     */
    uint32_t kernel_stack = (cpu_stack_pointer() - USER_CALL_STACK_MARGIN) & ~3U;

    if (thread->user_call_depth == THREAD_USER_CALL_DEPTH ||
        kernel_stack < thread->kernel_stack.base + USER_CALL_STACK_RESERVE) {
        return false;
    }

    ThreadUserCall *call = &thread->user_calls[thread->user_call_depth];
    TrapFrame *frame = (TrapFrame *) (uintptr_t) (kernel_stack - sizeof(TrapFrame));
    KernelContext enter;

    build_user_frame(frame, eip, user_esp);
    memset(&enter, 0, sizeof(enter));
    enter.esp = (uint32_t) (uintptr_t) frame;
    enter.eip = (uint32_t) (uintptr_t) trap_return;

    call->entry_stack = kernel_stack;
    thread->user_call_depth++;
    tss_set_kernel_stack(kernel_stack);

    context_switch(&call->resume, &enter);

    tss_set_kernel_stack(thread_entry_stack());
    *result_out = call->result;

    return true;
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

static void section_queues_init(void)
{
    if (!section_queues_ready) {
        object_pool_init(&section_queues, section_queue_slots, section_queue_storage,
                         sizeof(section_queue_storage[0]), THREAD_POOL_SIZE);
        section_queues_ready = true;
    }
}

static uint32_t section_name(ObjectPoolRef ref)
{
    return (ref.generation << SECTION_NAME_SLOT_BITS) | (ref.index + 1);
}

/*
 * The name comes back from the program's memory, so it is trusted for
 * nothing: the pool proves the slot, the generation, the type and that the
 * queue is this process's before it is used.
 */
static SectionQueue *find_section_queue(uint32_t name, ObjectPoolRef *ref_out)
{
    uint32_t slot = name & SECTION_NAME_SLOT_MASK;

    section_queues_init();

    if (slot == 0) {
        return NULL;
    }

    ref_out->index = slot - 1;
    ref_out->generation = name >> SECTION_NAME_SLOT_BITS;

    return object_pool_find(&section_queues, *ref_out, SECTION_QUEUE_TYPE,
                            process_id(current_thread->process));
}

void thread_queue_for_section(uint32_t *lock_semaphore)
{
    ObjectPoolRef ref;
    SectionQueue *queue = find_section_queue(*lock_semaphore, &ref);

    if (queue == NULL) {
        queue = object_pool_alloc(&section_queues, SECTION_QUEUE_TYPE,
                                  process_id(current_thread->process), &ref);
        if (queue == NULL) {
            panic("more critical-section queues than threads");
        }
        *lock_semaphore = section_name(ref);
    }

    ThreadWait *wait = &current_thread->wait;

    wait_queue_push(&queue->waiters, current_thread);
    wait->kind = ThreadWaitSection;
    wait->target = *lock_semaphore;
    wait->has_deadline = false;
}

Thread *thread_take_section_waiter(uint32_t *lock_semaphore)
{
    ObjectPoolRef ref;
    SectionQueue *queue = find_section_queue(*lock_semaphore, &ref);

    if (queue == NULL) {
        return NULL;
    }

    Thread *next = wait_queue_pop(&queue->waiters);

    if (wait_queue_count(&queue->waiters) == 0) {
        object_pool_free(&section_queues, ref);
        *lock_semaphore = 0;
    }

    return next;
}

uint32_t thread_section_queues_live(void)
{
    section_queues_init();

    return object_pool_live(&section_queues);
}

static void release_section_queues(const Win32Process *process)
{
    section_queues_init();
    object_pool_release_owner(&section_queues, process_id(process), NULL, NULL);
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

/* Compared as a difference, so a count that wraps between the two still orders them. */
void thread_expire_deadlines(uint32_t now)
{
    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &thread_pool.threads[i];

        if (waits_with_deadline(thread) && (int32_t) (now - thread->wait.deadline) >= 0) {
            scheduler_time_out(thread);
        }
    }
}

static bool reclaimable_now(const Thread *thread)
{
    return thread->reclaimable && thread->handle_refs == 0 && thread->state == ThreadTerminated &&
           thread != current_thread;
}

void thread_drop_handle(AddressSpace *space, Thread *thread)
{
    if (thread->handle_refs == 0) {
        panic("a thread handle was closed that held no reference");
    }

    thread->handle_refs--;

    if (reclaimable_now(thread)) {
        thread_destroy(space, thread);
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
 * A thread that ends only ever wakes threads of its own process, and a process
 * that ends stops every one of its threads, the blocked ones included: so a
 * thread waits only for a sibling. What the sibling returned comes back in the
 * waiter's own wait record, not from the sibling's slot.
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

void thread_park(void)
{
    if (current_thread == NULL || current_thread->state != ThreadRunning) {
        panic("thread_park called with no thread running");
    }

    current_thread->state = ThreadParked;
    scheduler_leave();
}

void thread_make_current(Thread *thread)
{
    current_thread = thread;

    /* PRABI-1 section 5: never back to ring 3 on another thread's kernel stack. */
    tss_set_kernel_stack(thread_entry_stack());

    gdt_set_thread_data(thread->tib, sizeof(Win32ThreadBlock));
    gdt_load_thread_selector();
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
