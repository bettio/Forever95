/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process.h"

#include "abi.h"
#include "char_device.h"
#include "handles.h"
#include "kernel32.h"
#include "libk.h"
#include "paging.h"
#include "panic.h"
#include "serial.h"
#include "thread.h"

/*
 * There is exactly one process, and the Win32 entry points that update it are
 * reached through the IAT with no argument of their own to carry a context
 * (AVMCCS-A005).
 */
struct Win32Process
{
    uint32_t exit_code;
    bool running;
    bool failed;
    bool detaching;
};

static Win32Process process_state;

/*
 * The handle namespace and its encoding belong to win32/handles; the one table
 * and the three slots that name the standard streams are process state
 * (architecture.md sections 5.5 and 5.7, ADR-030).
 */
static Win32HandleTable process_handles;

/*
 * stdin reads from bytes the boot handed over, and is an input that has
 * already ended when there were none. It refuses writes, which is what makes
 * WriteFile on stdin a refusal rather than a mistake (ADR-015).
 */
static CharDevice process_input;

/*
 * One device behind both output streams. A console gives stdout and stderr the
 * same screen, and two independently buffered devices over one UART could
 * interleave halves of two lines.
 */
static CharDevice process_output;

static uint32_t process_input_handle;
static uint32_t process_output_handle;
static uint32_t process_error_handle;

static uint32_t process_image_base_address;

/*
 * Too large for the kernel stack, and the one address space there is: the
 * program's region map and the directory it runs under, while it has one.
 */
static AddressSpace process_address_space_state;
static bool process_has_space;

/* Likewise: the DLLs of the one process, and far too large for a stack. */
static ModuleRegistry process_module_registry;

/*
 * The path the contract fixes for the initial profile. The command line and the
 * module path start out as the same text but are two arrays, not one: a program
 * is entitled to parse the command line in place, and the executable's own path
 * must not change when it does.
 */
#define PROCESS_IMAGE_PATH "C:\\APP.EXE"

static const char process_command_line_text[] = PROCESS_IMAGE_PATH;
static char process_module_path_text[] = PROCESS_IMAGE_PATH;

/*
 * NAME=VALUE entries, ASCII, ending in the empty entry that terminates the
 * block. The trailing NUL the compiler adds is that empty entry, so the block
 * ends in two zero bytes without one being written here twice.
 */
static const char process_environment_block[] = "PATH=C:\\\0"
                                                "TEMP=C:\\TEMP\0";

/*
 * The program is handed pointers to its command line and environment, so both
 * live in its own memory rather than the kernel's: one page of a reservation
 * just below the thread blocks, where lowest-fit placement never reaches, so
 * no DLL, stack or allocation moves for it (ADR-057). Each process gets fresh
 * copies, which it may change in place.
 */
#define PARAMETERS_COMMAND_LINE PROCESS_PARAMETERS_BASE
#define PARAMETERS_ENVIRONMENT (PROCESS_PARAMETERS_BASE + sizeof(process_command_line_text))

_Static_assert(PROCESS_PARAMETERS_BASE + PROCESS_PARAMETERS_SIZE == THREAD_TIB_AREA_BASE,
               "the process parameters sit just below the thread blocks");
_Static_assert(sizeof(process_command_line_text) + sizeof(process_environment_block) <=
                   VM_PAGE_SIZE,
               "the process parameters fit their page");

void process_startup(void);

extern uint32_t process_entry_esp;
extern uint32_t process_entry_eflags;
extern uint32_t process_entry_fs;

/*
 * kernel-abi.md section 10: an entry point that returns rather than calling
 * ExitProcess is treated as ExitProcess(0). This is the address the entry
 * point returns to, so it is reached by a plain ret with the application
 * stack still in place.
 */
static void entry_returned(void)
{
    process_exit(0);
}

typedef BOOL(WINAPI *DllEntryPoint)(uint32_t hinstDLL, DWORD fdwReason, void *lpvReserved);

/*
 * lpvReserved is non-NULL for a DLL loaded with the process and for the
 * detach at process exit, which is how a DllMain tells those apart from
 * LoadLibraryA and FreeLibrary (ADR-044). The call is an ordinary one: this
 * runs on the program's stack with its FS loaded, and the DLL's __stdcall
 * entry point takes its own arguments off that stack.
 */
static bool call_entry(const Module *module, uint32_t reason, void *reserved)
{
    DllEntryPoint entry =
        (DllEntryPoint) (uintptr_t) (module->image.base + module->headers.address_of_entry_point);

    return entry(module->image.base, reason, reserved) != 0;
}

static bool call_entry_for_process(const Module *module, uint32_t reason)
{
    return call_entry(module, reason, (void *) 1);
}

static bool call_entry_for_library(const Module *module, uint32_t reason)
{
    return call_entry(module, reason, NULL);
}

pe_error_t process_load_library(const char *name, uint32_t *handle_out)
{
    return modules_load_library(&process_module_registry, name, call_entry_for_library, handle_out);
}

bool process_free_library(uint32_t handle)
{
    return modules_free(&process_module_registry, handle, call_entry_for_library);
}

void process_attach_static(void)
{
    /* "DllMain " and the module name, which ADR-031's fault line carries. */
    static char reason[sizeof("DllMain ") + MODULES_NAME_SIZE];

    const Module *refused = modules_attach(&process_module_registry, call_entry_for_process);

    if (refused == NULL) {
        return;
    }

    memcpy(reason, "DllMain ", sizeof("DllMain ") - 1);
    memcpy(&reason[sizeof("DllMain ") - 1], refused->name, sizeof(refused->name));

    /* Windows 95 does not start a process one of whose DLLs refused to. */
    process_abort(reason);
}

void process_init(void)
{
    win32_handle_table_init(&process_handles);

    char_device_init_input(&process_input, NULL, 0);
    char_device_init(&process_output, true);

    process_input_handle =
        win32_handle_insert(&process_handles, Win32HandleCharInput, &process_input);
    process_output_handle =
        win32_handle_insert(&process_handles, Win32HandleCharOutput, &process_output);

    /*
     * stderr is a second handle over the same device rather than the same
     * value twice: a program is entitled to tell them apart, and only the
     * device behind them is shared.
     */
    process_error_handle =
        win32_handle_insert(&process_handles, Win32HandleCharOutput, &process_output);

    if (process_input_handle == WIN32_HANDLE_NONE || process_output_handle == WIN32_HANDLE_NONE ||
        process_error_handle == WIN32_HANDLE_NONE) {
        panic("the standard handles do not fit in the handle table");
    }
}

void process_set_input(const uint8_t *bytes, uint32_t length)
{
    char_device_init_input(&process_input, bytes, length);
}

bool process_std_handle(uint32_t selector, uint32_t *handle_out)
{
    switch (selector) {
    case STD_INPUT_HANDLE:
        *handle_out = process_input_handle;
        return true;

    case STD_OUTPUT_HANDLE:
        *handle_out = process_output_handle;
        return true;

    case STD_ERROR_HANDLE:
        *handle_out = process_error_handle;
        return true;

    default:
        return false;
    }
}

bool process_set_std_handle(uint32_t selector, uint32_t handle)
{
    switch (selector) {
    case STD_INPUT_HANDLE:
        process_input_handle = handle;
        return true;

    case STD_OUTPUT_HANDLE:
        process_output_handle = handle;
        return true;

    case STD_ERROR_HANDLE:
        process_error_handle = handle;
        return true;

    default:
        return false;
    }
}

bool process_close_handle(uint32_t handle)
{
    return win32_handle_remove(&process_handles, handle);
}

const Win32HandleEntry *process_find_handle(uint32_t handle)
{
    return win32_handle_lookup(&process_handles, handle);
}

/* Written through their own addresses: the space is the loaded one by now. */
static bool place_parameters(AddressSpace *space)
{
    uint32_t base;

    if (address_space_reserve(space, PROCESS_PARAMETERS_BASE, PROCESS_PARAMETERS_SIZE,
                              RegionReservation, PAGE_READWRITE, &base) != RegionsOk ||
        address_space_commit(space, base, VM_PAGE_SIZE, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk) {
        return false;
    }

    memcpy((void *) (uintptr_t) PARAMETERS_COMMAND_LINE, process_command_line_text,
           sizeof(process_command_line_text));
    memcpy((void *) (uintptr_t) PARAMETERS_ENVIRONMENT, process_environment_block,
           sizeof(process_environment_block));

    return true;
}

bool process_create_space(PhysAllocator *allocator)
{
    if (process_has_space) {
        process_destroy_space();
    }

    if (!address_space_create(&process_address_space_state, allocator, paging_kernel_space())) {
        return false;
    }

    process_has_space = true;
    paging_activate(&process_address_space_state.vm);

    return place_parameters(&process_address_space_state);
}

size_t process_destroy_space(void)
{
    if (!process_has_space) {
        return 0;
    }

    /*
     * The threads go first, while the arena their stacks and blocks are in
     * still exists. A directory must not be freed while CR3 still points at
     * it.
     */
    thread_destroy_process(&process_state, &process_address_space_state);
    paging_activate(paging_kernel_space());
    process_has_space = false;

    return address_space_destroy(&process_address_space_state);
}

Win32Process *process_current(void)
{
    return &process_state;
}

VmSpace *process_space(void)
{
    return process_has_space ? &process_address_space_state.vm : NULL;
}

AddressSpace *process_address_space(void)
{
    return &process_address_space_state;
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

void process_set_image(PhysRange image)
{
    process_image_base_address = image.base;
}

RegionMap *process_memory(void)
{
    return &process_address_space_state.regions;
}

ModuleRegistry *process_modules(void)
{
    return &process_module_registry;
}

char *process_command_line(void)
{
    return (char *) (uintptr_t) PARAMETERS_COMMAND_LINE;
}

const char *process_module_path(void)
{
    return process_module_path_text;
}

char *process_environment(void)
{
    return (char *) (uintptr_t) PARAMETERS_ENVIRONMENT;
}

uint32_t process_image_base(void)
{
    return process_image_base_address;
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
    info->hStdInput = process_input_handle;
    info->hStdOutput = process_output_handle;
    info->hStdError = process_error_handle;
}

void process_flush_output(void)
{
    char_device_flush(&process_output);
}

process_outcome_t process_run_image(Thread *thread, uint32_t entry)
{
    process_state.exit_code = 0;
    process_state.failed = false;
    process_state.detaching = false;
    process_state.running = true;

    process_entry_esp = 0;
    process_entry_eflags = 0;
    process_entry_fs = 0;

    TrapFrame *frame = thread_set_entry(thread, (uint32_t) (uintptr_t) process_startup,
                                        thread->stack_base + thread->stack_size);
    frame->ebx = entry;
    frame->edi = (uint32_t) (uintptr_t) entry_returned;

    thread_run(thread);

    process_state.running = false;

    return process_state.failed ? ProcessFailed : ProcessExited;
}

void process_entry_state(uint32_t *esp_out, uint32_t *eflags_out, uint32_t *fs_out)
{
    *esp_out = process_entry_esp;
    *eflags_out = process_entry_eflags;
    *fs_out = process_entry_fs & 0xFFFFU;
}

uint32_t process_exit_code(void)
{
    return process_state.exit_code;
}

__attribute__((noreturn)) void process_exit(uint32_t code)
{
    if (!process_state.running) {
        panic("ExitProcess called with no process running");
    }

    process_state.exit_code = code;

    /*
     * Every DLL hears the process end before its output is flushed, since a
     * detach may still write. One that calls ExitProcess itself ends the
     * process there, without starting the detach again (ADR-044).
     */
    if (!process_state.detaching) {
        process_state.detaching = true;
        modules_detach(&process_module_registry, call_entry_for_process);
    }

    process_flush_output();

    /*
     * The process controller decides what termination means; the test layer
     * observes it afterwards. Reaching QEMU's debug exit port from here would
     * make the Win32 layer part of the test harness.
     */
    thread_exit();
}

__attribute__((noreturn)) void process_abort(const char *reason)
{
    process_flush_output();

    serial_write("APP: fault ");
    serial_write_line(reason);

    if (!process_state.running) {
        panic("an application fault was reported outside a process");
    }

    /*
     * No exit code, for the same reason an unimplemented entry point leaves
     * none: the program did not terminate, it was stopped.
     */
    process_state.failed = true;

    thread_exit();
}

__attribute__((noreturn)) void process_unimplemented(const char *name)
{
    process_flush_output();

    serial_write("K32_UNIMPLEMENTED: ");
    serial_write_line(name);

    if (!process_state.running) {
        panic("an unimplemented Win32 entry point was reached outside a process");
    }

    /*
     * Deliberately no exit code: the caller never got an answer, so giving the
     * run one would let it look like an ordinary termination.
     */
    process_state.failed = true;

    thread_exit();
}
