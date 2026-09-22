/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process.h"

#include "abi.h"
#include "char_device.h"
#include "handles.h"
#include "idt.h"
#include "k32_image.h"
#include "k32_registry.h"
#include "kernel32.h"
#include "libk.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "scheduler.h"
#include "serial.h"
#include "syscall.h"
#include "thread.h"
#include "user_startup.h"

/*
 * "C:\" and the boot object's file name: where the executable was, as far as
 * the program can tell. The command line and the module path start out as the
 * same text but are two copies, not one: a program is entitled to parse the
 * command line in place, and the executable's own path must not change when
 * it does.
 */
#define PROCESS_IMAGE_DIRECTORY "C:\\"
#define PROCESS_IMAGE_PATH_SIZE PROCESS_COMMAND_LINE_SIZE

/*
 * Everything a program can observe of its process, and everything the kernel
 * keeps for it. The Win32 entry points that read it are reached through the
 * IAT with no argument of their own to carry a context (AVMCCS-A005), so they
 * reach the current process.
 */
struct Win32Process
{
    uint32_t exit_code;
    bool running;
    bool failed;
    bool faulted;
    bool detaching;

    /*
     * The handle namespace and its encoding belong to win32/handles; the
     * table and the three slots that name the standard streams are the
     * process's (architecture.md sections 5.5 and 5.7, ADR-030).
     */
    Win32HandleTable handles;

    /*
     * stdin reads from bytes the boot handed over, and is an input that has
     * already ended when there were none. It refuses writes, which is what
     * makes WriteFile on stdin a refusal rather than a mistake (ADR-015).
     */
    CharDevice input;

    /*
     * One device behind both output streams. A console gives stdout and
     * stderr the same screen, and two independently buffered devices over one
     * UART could interleave halves of two lines.
     */
    CharDevice output;

    uint32_t input_handle;
    uint32_t output_handle;
    uint32_t error_handle;

    uint32_t image_base;
    char image_path[PROCESS_IMAGE_PATH_SIZE];

    /* The region map and the directory the program runs under (ADR-054). */
    AddressSpace space;
    bool has_space;

    ModuleRegistry modules;

    /* Which TLS slots TlsAlloc has given out; each thread holds its own values. */
    uint32_t tls_used[THREAD_TLS_SLOTS / 32];

    /* The thread the program starts on, from the moment it has one. */
    Thread *primary;

    /* Where the loader put the program, and what it imported. */
    LoadedImage image;
    PeImportSummary imports;

    /*
     * What the thread arrived with, as the CPU pushed it when the startup
     * code's first instruction entered the kernel. Nothing but the thread's
     * own trap frame can have produced these, so a test reads them as
     * evidence that the thread was entered through it.
     */
    ProcessEntryState entry;

    /* Which module each attach entry of the startup block stands for, by slot. */
    size_t attach_slots[USER_STARTUP_LIST_LEN];
    uint32_t attach_len;
    uint32_t detach_len;

    /* "DllMain " and the module name, which ADR-031's fault line carries. */
    char refusal[sizeof("DllMain ") + MODULES_NAME_SIZE];
};

/*
 * Every process there can be, at the slot the pool gives it. Far too large for
 * any stack, and all-zero is every slot free.
 */
static ProcessPool process_pool;
static Win32Process processes[PROCESS_POOL_SIZE];

/*
 * The process whose startup lists are being written. The module registry's
 * attach and detach walks call back with the module alone, so this is how
 * the callbacks know which process they write for.
 */
static Win32Process *recording;

/*
 * NAME=VALUE entries, ASCII, ending in the empty entry that terminates the
 * block. The trailing NUL the compiler adds is that empty entry, so the block
 * ends in two zero bytes without one being written here twice.
 */
static const char process_environment_block[] = "PATH=C:\\\0"
                                                "TEMP=C:\\TEMP\0"
                                                "COMSPEC=C:\\WINDOWS\\COMMAND.COM\0";

/*
 * The program is handed pointers to its command line and environment, so both
 * live in its own memory rather than the kernel's: one page of a reservation
 * just below the thread blocks, where lowest-fit placement never reaches, so
 * no DLL, stack or allocation moves for it (ADR-057). Each process gets fresh
 * copies, which it may change in place.
 */
#define PARAMETERS_COMMAND_LINE PROCESS_PARAMETERS_BASE
#define PARAMETERS_ENVIRONMENT (PROCESS_PARAMETERS_BASE + PROCESS_IMAGE_PATH_SIZE)

_Static_assert(PROCESS_PARAMETERS_BASE + PROCESS_PARAMETERS_SIZE == THREAD_TIB_AREA_BASE,
               "the process parameters sit just below the thread blocks");
_Static_assert(sizeof(process_environment_block) <= PROCESS_ENVIRONMENT_SIZE,
               "the environment fits its part of the page");

/*
 * The startup block is read-only to the program and holds, for each DLL the
 * startup code will call, where its DllMain is (ADR-058).
 */
_Static_assert(USER_STARTUP_BLOCK == PROCESS_PARAMETERS_BASE + VM_PAGE_SIZE,
               "the startup block is the page after the command line");
_Static_assert(USER_STARTUP_BLOCK_SIZE <= VM_PAGE_SIZE, "the startup block fits its page");
_Static_assert(USER_STARTUP_LIST_LEN >= MODULES_CAPACITY,
               "every DLL of the process fits a startup list");

/*
 * Every implicit accessor below is for the current process, which has to
 * exist: the controller names the process it works on instead (ADR-064).
 */
static Win32Process *current(void)
{
    Win32Process *process = process_current();

    if (process == NULL) {
        panic("process state was reached with no current process");
    }

    return process;
}

/*
 * LoadLibraryA and FreeLibrary run a DllMain in the middle of serving the
 * program, so the call goes out from the gate into ring 3 and comes back
 * through it (ADR-058). The arguments go below the program's stack pointer as
 * a __stdcall caller would push them, with the startup code's callback return
 * as the return address. lpvReserved is NULL, which is how a DllMain tells
 * these apart from the attach and detach the startup code sends (ADR-044).
 */
static bool call_entry_for_library(const Module *module, uint32_t reason)
{
    TrapFrame *caller = syscall_frame();

    if (caller == NULL) {
        panic("a DllMain was due outside the syscall gate");
    }

    uint32_t words[] = {k32_image_user_code_address(USER_STARTUP_CALLBACK_RETURN),
                        module->image.base, reason, 0};
    uint32_t user_esp = caller->user_esp - (uint32_t) sizeof(words);
    uint32_t result;

    if (!user_copy_to(process_space(), user_esp, words, sizeof(words))) {
        process_abort("syscall stack");
    }

    if (!thread_call_user(module->image.base + module->headers.address_of_entry_point, user_esp,
                          &result)) {
        process_abort("DllMain depth");
    }

    return result != 0;
}

/*
 * The block is read-only to the program, so it is written through its frame
 * rather than through the address the program sees.
 */
static void put_startup_word(const Win32Process *process, uint32_t offset, uint32_t value)
{
    uint32_t pa;

    if (!vm_lookup(process_space_of(process), USER_STARTUP_BLOCK + offset, &pa, NULL)) {
        panic("the startup block is not mapped");
    }

    memcpy(phys_to_virt(pa), &value, sizeof(value));
}

static void put_startup_entry(const Win32Process *process, uint32_t list, uint32_t index,
                              const Module *module)
{
    uint32_t at = list + index * USER_STARTUP_LIST_ENTRY_SIZE;

    put_startup_word(process, at, module->image.base + module->headers.address_of_entry_point);
    put_startup_word(process, at + sizeof(uint32_t), module->image.base);
}

/*
 * Stands in for the DllMain call while the list is written: the module counts
 * as attached from here, and the startup code makes the call itself.
 */
static bool record_attach(const Module *module, uint32_t reason)
{
    (void) reason;

    recording->attach_slots[recording->attach_len] = (size_t) (module - recording->modules.modules);
    put_startup_entry(recording, USER_STARTUP_ATTACH_LIST, recording->attach_len, module);
    recording->attach_len++;

    return true;
}

static bool record_detach(const Module *module, uint32_t reason)
{
    (void) reason;

    put_startup_entry(recording, USER_STARTUP_DETACH_LIST, recording->detach_len, module);
    recording->detach_len++;

    return true;
}

static uint32_t exit_process_thunk(void)
{
    uint32_t id;

    if (!k32_registry_find("ExitProcess", &id)) {
        panic("KERNEL32 has no ExitProcess");
    }

    return k32_image_thunk_address(id);
}

/* Everything the startup code needs before the program's first instruction. */
static void fill_startup_block(Win32Process *process, uint32_t entry)
{
    process->attach_len = 0;
    process->detach_len = 0;

    recording = process;
    const Module *refused = modules_attach(&process->modules, record_attach);
    recording = NULL;

    if (refused != NULL) {
        panic("recording a DLL attach cannot be refused");
    }

    put_startup_word(process, USER_STARTUP_EXE_ENTRY, entry);
    put_startup_word(process, USER_STARTUP_EXIT_PROCESS, exit_process_thunk());
    put_startup_word(process, USER_STARTUP_ATTACH_COUNT, process->attach_len);
    put_startup_word(process, USER_STARTUP_DETACH_COUNT, 0);
}

pe_error_t process_load_library(const char *name, uint32_t *handle_out)
{
    return modules_load_library(&current()->modules, name, call_entry_for_library, handle_out);
}

bool process_free_library(uint32_t handle)
{
    return modules_free(&current()->modules, handle, call_entry_for_library);
}

void process_startup_entered(const TrapFrame *frame)
{
    current()->entry.esp = trap_frame_interrupted_esp(frame);
    current()->entry.eflags = frame->eflags;
    current()->entry.cs = TRAP_FRAME_SELECTOR(frame->cs);
    current()->entry.ss = TRAP_FRAME_SELECTOR(frame->user_ss);
    current()->entry.fs = TRAP_FRAME_SELECTOR(frame->fs);

    /*
     * Announced once the thread has run an instruction of its own, so the
     * marker is evidence that it got there rather than an announcement that
     * it was about to.
     */
    serial_write_line("APP: entered");
}

__attribute__((noreturn)) void process_attach_refused(uint32_t index)
{
    /* "DllMain " and the module name, which ADR-031's fault line carries. */
    static char reason[sizeof("DllMain ") + MODULES_NAME_SIZE];

    if (index >= current()->attach_len) {
        process_abort("syscall 0000F002");
    }

    /* The refusing DLL and every one after it never attached. */
    for (uint32_t i = index; i < current()->attach_len; i++) {
        current()->modules.modules[current()->attach_slots[i]].attached = false;
    }

    const Module *refused = &current()->modules.modules[current()->attach_slots[index]];

    memcpy(reason, "DllMain ", sizeof("DllMain ") - 1);
    memcpy(&reason[sizeof("DllMain ") - 1], refused->name, sizeof(refused->name));

    /* Windows 95 does not start a process one of whose DLLs refused to. */
    process_abort(reason);
}

void process_set_input(Win32Process *process, const uint8_t *bytes, uint32_t length)
{
    char_device_init_input(&process->input, bytes, length);
}

bool process_std_handle(uint32_t selector, uint32_t *handle_out)
{
    switch (selector) {
    case STD_INPUT_HANDLE:
        *handle_out = current()->input_handle;
        return true;

    case STD_OUTPUT_HANDLE:
        *handle_out = current()->output_handle;
        return true;

    case STD_ERROR_HANDLE:
        *handle_out = current()->error_handle;
        return true;

    default:
        return false;
    }
}

bool process_set_std_handle(uint32_t selector, uint32_t handle)
{
    switch (selector) {
    case STD_INPUT_HANDLE:
        current()->input_handle = handle;
        return true;

    case STD_OUTPUT_HANDLE:
        current()->output_handle = handle;
        return true;

    case STD_ERROR_HANDLE:
        current()->error_handle = handle;
        return true;

    default:
        return false;
    }
}

bool process_close_handle(uint32_t handle)
{
    const Win32HandleEntry *entry = win32_handle_lookup(&current()->handles, handle);

    if (entry == NULL) {
        return false;
    }

    Thread *thread = entry->type == Win32HandleThread ? (Thread *) entry->object : NULL;

    win32_handle_remove(&current()->handles, handle);

    if (thread != NULL) {
        thread_drop_handle(&current()->space, thread);
    }

    return true;
}

const Win32HandleEntry *process_find_handle(uint32_t handle)
{
    return win32_handle_lookup(&current()->handles, handle);
}

const Win32HandleEntry *process_find_device(uint32_t handle)
{
    const Win32HandleEntry *entry = process_find_handle(handle);

    if (entry == NULL ||
        (entry->type != Win32HandleCharInput && entry->type != Win32HandleCharOutput)) {
        return NULL;
    }

    return entry;
}

Thread *process_find_thread(uint32_t handle)
{
    const Win32HandleEntry *entry = process_find_handle(handle);

    if (entry == NULL || entry->type != Win32HandleThread) {
        return NULL;
    }

    return (Thread *) entry->object;
}

uint32_t process_add_handle(win32_handle_type_t type, void *object)
{
    return win32_handle_insert(&current()->handles, type, object);
}

bool process_tls_alloc(uint32_t *slot_out)
{
    for (uint32_t slot = 0; slot < THREAD_TLS_SLOTS; slot++) {
        uint32_t bit = 1U << (slot % 32);

        if ((current()->tls_used[slot / 32] & bit) != 0) {
            continue;
        }

        current()->tls_used[slot / 32] |= bit;
        thread_clear_tls_slot(current(), slot);
        *slot_out = slot;

        return true;
    }

    return false;
}

bool process_tls_allocated(uint32_t slot)
{
    return slot < THREAD_TLS_SLOTS && (current()->tls_used[slot / 32] & (1U << (slot % 32))) != 0;
}

bool process_tls_free(uint32_t slot)
{
    if (!process_tls_allocated(slot)) {
        return false;
    }

    current()->tls_used[slot / 32] &= ~(1U << (slot % 32));

    return true;
}

/* Written through their own addresses: the space is the loaded one by now. */
static bool place_parameters(Win32Process *process)
{
    AddressSpace *space = &process->space;
    uint32_t base;

    if (address_space_reserve(space, PROCESS_PARAMETERS_BASE, PROCESS_PARAMETERS_SIZE,
                              RegionReservation, PAGE_READWRITE, &base) != RegionsOk ||
        address_space_commit(space, base, VM_PAGE_SIZE, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk ||
        address_space_commit(space, USER_STARTUP_BLOCK, VM_PAGE_SIZE, PAGE_READONLY, VmPageUser) !=
            RegionsOk) {
        return false;
    }

    memcpy((void *) (uintptr_t) PARAMETERS_COMMAND_LINE, process->image_path,
           sizeof(process->image_path));
    memcpy((void *) (uintptr_t) PARAMETERS_ENVIRONMENT, process_environment_block,
           sizeof(process_environment_block));

    return true;
}

static bool set_image_path(Win32Process *process, const char *image_name)
{
    size_t directory_len = sizeof(PROCESS_IMAGE_DIRECTORY) - 1;
    size_t name_len = strlen(image_name);

    if (name_len == 0 || directory_len + name_len >= sizeof(process->image_path)) {
        return false;
    }

    memcpy(process->image_path, PROCESS_IMAGE_DIRECTORY, directory_len);
    memcpy(&process->image_path[directory_len], image_name, name_len + 1);

    return true;
}

static bool init_standard_handles(Win32Process *process)
{
    win32_handle_table_init(&process->handles);

    char_device_init_input(&process->input, NULL, 0);
    char_device_init(&process->output, true);

    process->input_handle =
        win32_handle_insert(&process->handles, Win32HandleCharInput, &process->input);
    process->output_handle =
        win32_handle_insert(&process->handles, Win32HandleCharOutput, &process->output);

    /*
     * stderr is a second handle over the same device rather than the same
     * value twice: a program is entitled to tell them apart, and only the
     * device behind them is shared.
     */
    process->error_handle =
        win32_handle_insert(&process->handles, Win32HandleCharOutput, &process->output);

    return process->input_handle != WIN32_HANDLE_NONE &&
           process->output_handle != WIN32_HANDLE_NONE &&
           process->error_handle != WIN32_HANDLE_NONE;
}

process_create_error_t process_create(PhysAllocator *allocator, const char *image_name,
                                      Win32Process **process_out)
{
    uint32_t slot;

    if (!process_pool_alloc(&process_pool, &slot)) {
        return ProcessCreatePoolFull;
    }

    Win32Process *process = &processes[slot];

    memset(process, 0, sizeof(*process));

    if (!set_image_path(process, image_name)) {
        process_pool_free(&process_pool, slot);
        return ProcessCreateBadName;
    }

    if (!init_standard_handles(process)) {
        panic("the standard handles do not fit in the handle table");
    }

    if (!address_space_create(&process->space, allocator, paging_kernel_space())) {
        process_pool_free(&process_pool, slot);
        return ProcessCreateNoMemory;
    }

    process->has_space = true;
    execution_context_load_space(process);

    if (!place_parameters(process)) {
        process_reap(process);
        return ProcessCreateNoMemory;
    }

    *process_out = process;

    return ProcessCreateOk;
}

size_t process_reap(Win32Process *process)
{
    size_t left_mapped = 0;

    if (process->has_space) {
        /*
         * The threads go first, while the arena their stacks and blocks are
         * in still exists. A directory must not be freed while CR3 still
         * points at it.
         */
        thread_destroy_process(process, &process->space);
        execution_context_load_space(NULL);
        process->has_space = false;

        left_mapped = address_space_destroy(&process->space);
    }

    execution_context_forget(process);

    process_pool_free(&process_pool, (uint32_t) (process - processes));

    return left_mapped;
}

VmSpace *process_vm_space(Win32Process *process)
{
    return process->has_space ? &process->space.vm : NULL;
}

static void set_state(Win32Process *process, process_slot_state_t state)
{
    process_pool.slots[process - processes].state = state;
}

uint32_t process_id(const Win32Process *process)
{
    return process_pool.slots[process - processes].pid;
}

size_t process_count(void)
{
    return process_pool_count(&process_pool);
}

VmSpace *process_space(void)
{
    Win32Process *process = process_current();

    return process != NULL ? process_vm_space(process) : NULL;
}

const VmSpace *process_space_of(const Win32Process *process)
{
    return process->has_space ? &process->space.vm : NULL;
}

AddressSpace *process_address_space(void)
{
    return &current()->space;
}

AddressSpace *process_address_space_of(Win32Process *process)
{
    return &process->space;
}

LoadedImage *process_loaded_image(void)
{
    return &current()->image;
}

LoadedImage *process_loaded_image_of(Win32Process *process)
{
    return &process->image;
}

PeImportSummary *process_import_summary(void)
{
    return &current()->imports;
}

PeImportSummary *process_import_summary_of(Win32Process *process)
{
    return &process->imports;
}

bool process_user_readable(const void *pointer, uint32_t size)
{
    const VmSpace *space = process_space();

    return space != NULL && user_range_readable(space, (uint32_t) (uintptr_t) pointer, size);
}

bool process_user_writable(const void *pointer, uint32_t size)
{
    const VmSpace *space = process_space();

    return space != NULL && user_range_writable(space, (uint32_t) (uintptr_t) pointer, size);
}

user_access_result_t process_user_string(char *dest, size_t dest_size, const char *pointer)
{
    const VmSpace *space = process_space();

    if (space == NULL) {
        return UserAccessFault;
    }

    return user_copy_string(space, dest, dest_size, (uint32_t) (uintptr_t) pointer);
}

void process_set_image(Win32Process *process, PhysRange image)
{
    process->image_base = image.base;
}

RegionMap *process_memory(void)
{
    return &current()->space.regions;
}

ModuleRegistry *process_modules(void)
{
    return &current()->modules;
}

ModuleRegistry *process_modules_of(Win32Process *process)
{
    return &process->modules;
}

char *process_command_line(void)
{
    return (char *) (uintptr_t) PARAMETERS_COMMAND_LINE;
}

const char *process_module_path(void)
{
    return current()->image_path;
}

char *process_environment(void)
{
    return (char *) (uintptr_t) PARAMETERS_ENVIRONMENT;
}

uint32_t process_image_base(void)
{
    return current()->image_base;
}

void process_startup_info(STARTUPINFOA *info)
{
    /*
     * Everything the contract does not name is zero, and it is zeroed here
     * rather than left alone: the caller's block is its own memory and may
     * arrive holding anything at all.
     */
    for (size_t offset = 0; offset < sizeof(*info); offset++) {
        ((uint8_t *) info)[offset] = 0;
    }

    info->cb = sizeof(*info);
    info->dwFlags = STARTF_USESTDHANDLES;
    info->hStdInput = current()->input_handle;
    info->hStdOutput = current()->output_handle;
    info->hStdError = current()->error_handle;
}

void process_flush_output(void)
{
    char_device_flush(&current()->output);
}

thread_error_t process_create_primary_thread(Win32Process *process)
{
    thread_error_t error =
        thread_create(process, &process->space, THREAD_STACK_SIZE, &process->primary);

    if (error == ThreadOk) {
        thread_make_current(process->primary);
        set_state(process, ProcessSlotReady);
    }

    return error;
}

Thread *process_primary_thread(const Win32Process *process)
{
    return process->primary;
}

thread_error_t process_create_thread(Win32Process *process, uint32_t stack_size, uint32_t start,
                                     uint32_t argument, Thread **thread_out)
{
    if (process->primary == NULL) {
        panic("a thread was added to a process that has no primary thread");
    }

    /* The new thread's block is filled in through its own address. */
    execution_context_load_space(process);

    thread_error_t error = thread_create(process, &process->space, stack_size, thread_out);

    if (error == ThreadOk) {
        thread_set_start(*thread_out, start, argument);
    }

    return error;
}

/*
 * Every path that ends a process comes through here, from whichever of its
 * threads ended it, and possibly while the controller is not the one running:
 * with a scheduler, the thread that runs next may belong to another process.
 * None of the process's other threads runs again, whether it was waiting for
 * the CPU or not (protected-runtime spec section 9.4).
 */
static void end(Win32Process *process)
{
    thread_stop_others(process, thread_current());
    process->running = false;
    set_state(process, ProcessSlotExited);
}

process_outcome_t process_outcome(const Win32Process *process)
{
    if (process->running) {
        return ProcessStalled;
    }

    if (process->faulted) {
        return ProcessFaulted;
    }

    return process->failed ? ProcessFailed : ProcessExited;
}

/* Until the thread ends or parks; the process is current while it runs. */
static process_outcome_t run_until_stopped(Win32Process *process, Thread *thread)
{
    execution_context_load_space(process);
    set_state(process, ProcessSlotRunning);

    thread_run(thread);

    if (thread->state == ThreadParked) {
        set_state(process, ProcessSlotParked);
        return ProcessParked;
    }

    return process_outcome(process);
}

/* Everything a primary thread needs before its first instruction runs. */
static Thread *prepare_start(Win32Process *process)
{
    Thread *thread = process->primary;

    if (thread == NULL || thread->state != ThreadNew) {
        panic("a process was started without a new primary thread");
    }

    execution_context_load_space(process);

    process->exit_code = 0;
    process->failed = false;
    process->faulted = false;
    process->detaching = false;
    process->running = true;

    memset(&process->entry, 0, sizeof(process->entry));

    fill_startup_block(process, process->image.entry_point);
    thread_set_entry(thread, k32_image_user_code_address(USER_STARTUP_START),
                     thread->stack_base + thread->stack_size);

    return thread;
}

process_outcome_t process_start(Win32Process *process)
{
    return run_until_stopped(process, prepare_start(process));
}

void process_queue(Win32Process *process)
{
    Thread *thread = prepare_start(process);

    set_state(process, ProcessSlotRunning);
    scheduler_add(thread);
}

process_outcome_t process_resume(Win32Process *process)
{
    Thread *thread = process->primary;

    if (thread == NULL || thread->state != ThreadParked) {
        panic("a process was resumed without a parked primary thread");
    }

    return run_until_stopped(process, thread);
}

ProcessEntryState process_entry_state(void)
{
    return current()->entry;
}

uint32_t process_exit_code(void)
{
    return current()->exit_code;
}

uint32_t process_exit_code_of(const Win32Process *process)
{
    return process->exit_code;
}

void process_exit(uint32_t code)
{
    if (!current()->running) {
        panic("ExitProcess called with no process running");
    }

    current()->exit_code = code;

    /*
     * The other threads stop before any DLL hears the process end, so no
     * DllMain runs next to a thread of the process (spec section 9.4).
     */
    thread_stop_others(current(), thread_current());

    /*
     * Every DLL hears the process end before its output is flushed, since a
     * detach may still write. The detaches are the program's code, so the
     * thread leaves ExitProcess for the startup code's detach loop, which
     * makes the calls and then comes back through process_detached. One that
     * calls ExitProcess itself ends the process there, without starting the
     * detach again (ADR-044).
     */
    if (!current()->detaching) {
        current()->detaching = true;
        current()->detach_len = 0;
        recording = current();
        modules_detach(&current()->modules, record_detach);
        recording = NULL;

        if (current()->detach_len > 0) {
            TrapFrame *frame = syscall_frame();

            if (frame == NULL) {
                panic("ExitProcess called outside the syscall gate");
            }

            put_startup_word(current(), USER_STARTUP_DETACH_COUNT, current()->detach_len);
            frame->eip = k32_image_user_code_address(USER_STARTUP_DETACH);
            frame->eflags &= ~TRAP_FRAME_EFLAGS_DIRECTION;

            return;
        }
    }

    process_detached();
}

void process_end_thread(uint32_t code)
{
    if (!thread_others_live(current(), thread_current())) {
        process_exit(code);
        return;
    }

    thread_return(code);
}

__attribute__((noreturn)) void process_detached(void)
{
    if (!current()->running) {
        panic("a process ended with no process running");
    }

    process_flush_output();

    /*
     * The process controller decides what termination means; the test layer
     * observes it afterwards. Reaching QEMU's debug exit port from here would
     * make the Win32 layer part of the test harness.
     */
    end(current());
    thread_exit();
}

__attribute__((noreturn)) void process_abort(const char *reason)
{
    process_flush_output();

    serial_write("APP: fault ");
    serial_write_line(reason);

    if (!current()->running) {
        panic("an application fault was reported outside a process");
    }

    /*
     * No exit code, for the same reason an unimplemented entry point leaves
     * none: the program did not terminate, it was stopped.
     */
    current()->failed = true;
    end(current());

    thread_exit();
}

#define VECTOR_DIVIDE_ERROR 0x00U
#define VECTOR_INVALID_OPCODE 0x06U
#define VECTOR_GENERAL_PROTECTION 0x0DU
#define VECTOR_PAGE_FAULT 0x0EU

/*
 * Exception codes as Win32 reports them. A #GP with a privileged or port
 * instruction at the faulting address is the one case told apart: it is what
 * a program trying cli, sti, hlt or in/out gets on Windows 95.
 */
#define STATUS_ACCESS_VIOLATION 0xC0000005U
#define STATUS_ILLEGAL_INSTRUCTION 0xC000001DU
#define STATUS_INTEGER_DIVIDE_BY_ZERO 0xC0000094U
#define STATUS_PRIVILEGED_INSTRUCTION 0xC0000096U

static bool is_privileged_opcode(uint8_t opcode)
{
    return opcode == 0xFA || opcode == 0xFB || opcode == 0xF4 ||
           (opcode >= 0xE4 && opcode <= 0xE7) || (opcode >= 0xEC && opcode <= 0xEF) ||
           (opcode >= 0x6C && opcode <= 0x6F);
}

static uint32_t exception_code(const TrapFrame *frame)
{
    uint8_t opcode;

    switch (frame->vector) {
    case VECTOR_DIVIDE_ERROR:
        return STATUS_INTEGER_DIVIDE_BY_ZERO;

    case VECTOR_INVALID_OPCODE:
        return STATUS_ILLEGAL_INSTRUCTION;

    case VECTOR_GENERAL_PROTECTION:
        if (process_space() != NULL &&
            user_copy_from(process_space(), &opcode, frame->eip, sizeof(opcode)) &&
            is_privileged_opcode(opcode)) {
            return STATUS_PRIVILEGED_INSTRUCTION;
        }
        return STATUS_ACCESS_VIOLATION;

    default:
        return STATUS_ACCESS_VIOLATION;
    }
}

static void write_hex2(uint32_t value)
{
    static const char digits[] = "0123456789ABCDEF";

    serial_putc(digits[(value >> 4) & 0xFU]);
    serial_putc(digits[value & 0xFU]);
}

__attribute__((noreturn)) void process_fault(const TrapFrame *frame, uint32_t cr2)
{
    const Thread *thread = thread_current();
    uint32_t code = exception_code(frame);

    process_flush_output();

    serial_write("USER_EXCEPTION: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" tid=");
    serial_write_dec(thread != NULL ? thread->tid : 0);
    serial_write(" vector=");
    write_hex2(frame->vector);
    serial_write(" eip=");
    serial_write_hex8(frame->eip);
    serial_write(" error=");
    serial_write_hex8(frame->error_code);
    serial_write(" cr2=");
    serial_write_hex8(cr2);
    serial_putc('\n');

    if (frame->vector == VECTOR_PAGE_FAULT) {
        idt_report_page_fault(frame, cr2);
    }

    serial_write("PROCESS_EXIT: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" reason=exception code=");
    serial_write_hex8(code);
    serial_putc('\n');

    if (!current()->running) {
        panic("a ring 3 exception was raised with no process running");
    }

    current()->exit_code = code;
    current()->faulted = true;
    end(current());

    thread_exit();
}

__attribute__((noreturn)) void process_unimplemented(const char *name)
{
    process_flush_output();

    serial_write("K32_UNIMPLEMENTED: ");
    serial_write_line(name);

    if (!current()->running) {
        panic("an unimplemented Win32 entry point was reached outside a process");
    }

    /*
     * Deliberately no exit code: the caller never got an answer, so giving the
     * run one would let it look like an ordinary termination.
     */
    current()->failed = true;
    end(current());

    thread_exit();
}
