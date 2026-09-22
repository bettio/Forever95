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
#include "serial.h"
#include "syscall.h"
#include "thread.h"
#include "user_startup.h"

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
    bool faulted;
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
 * What the thread arrived with, as the CPU pushed it when the startup code's
 * first instruction entered the kernel. Nothing but the thread's own trap
 * frame can have produced these, so a test reads them as evidence that the
 * thread was entered through it.
 */
static ProcessEntryState process_entry;

/* Which module each attach entry of the startup block stands for, by slot. */
static size_t startup_attach_slots[USER_STARTUP_LIST_LEN];
static uint32_t startup_attach_len;
static uint32_t startup_detach_len;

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
static void put_startup_word(uint32_t offset, uint32_t value)
{
    uint32_t pa;

    if (!vm_lookup(process_space(), USER_STARTUP_BLOCK + offset, &pa, NULL)) {
        panic("the startup block is not mapped");
    }

    memcpy(phys_to_virt(pa), &value, sizeof(value));
}

static void put_startup_entry(uint32_t list, uint32_t index, const Module *module)
{
    uint32_t at = list + index * USER_STARTUP_LIST_ENTRY_SIZE;

    put_startup_word(at, module->image.base + module->headers.address_of_entry_point);
    put_startup_word(at + sizeof(uint32_t), module->image.base);
}

/*
 * Stands in for the DllMain call while the list is written: the module counts
 * as attached from here, and the startup code makes the call itself.
 */
static bool record_attach(const Module *module, uint32_t reason)
{
    (void) reason;

    startup_attach_slots[startup_attach_len] = (size_t) (module - process_module_registry.modules);
    put_startup_entry(USER_STARTUP_ATTACH_LIST, startup_attach_len, module);
    startup_attach_len++;

    return true;
}

static bool record_detach(const Module *module, uint32_t reason)
{
    (void) reason;

    put_startup_entry(USER_STARTUP_DETACH_LIST, startup_detach_len, module);
    startup_detach_len++;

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
static void fill_startup_block(uint32_t entry)
{
    startup_attach_len = 0;
    startup_detach_len = 0;

    const Module *refused = modules_attach(&process_module_registry, record_attach);

    if (refused != NULL) {
        panic("recording a DLL attach cannot be refused");
    }

    put_startup_word(USER_STARTUP_EXE_ENTRY, entry);
    put_startup_word(USER_STARTUP_EXIT_PROCESS, exit_process_thunk());
    put_startup_word(USER_STARTUP_ATTACH_COUNT, startup_attach_len);
    put_startup_word(USER_STARTUP_DETACH_COUNT, 0);
}

pe_error_t process_load_library(const char *name, uint32_t *handle_out)
{
    return modules_load_library(&process_module_registry, name, call_entry_for_library, handle_out);
}

bool process_free_library(uint32_t handle)
{
    return modules_free(&process_module_registry, handle, call_entry_for_library);
}

void process_startup_entered(const TrapFrame *frame)
{
    process_entry.esp = trap_frame_interrupted_esp(frame);
    process_entry.eflags = frame->eflags;
    process_entry.cs = TRAP_FRAME_SELECTOR(frame->cs);
    process_entry.ss = TRAP_FRAME_SELECTOR(frame->user_ss);
    process_entry.fs = TRAP_FRAME_SELECTOR(frame->fs);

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

    if (index >= startup_attach_len) {
        process_abort("syscall 0000F002");
    }

    /* The refusing DLL and every one after it never attached. */
    for (uint32_t i = index; i < startup_attach_len; i++) {
        process_module_registry.modules[startup_attach_slots[i]].attached = false;
    }

    const Module *refused = &process_module_registry.modules[startup_attach_slots[index]];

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
                             VmPageWritable | VmPageUser) != RegionsOk ||
        address_space_commit(space, USER_STARTUP_BLOCK, VM_PAGE_SIZE, PAGE_READONLY, VmPageUser) !=
            RegionsOk) {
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
    process_state.faulted = false;
    process_state.detaching = false;
    process_state.running = true;

    memset(&process_entry, 0, sizeof(process_entry));

    fill_startup_block(entry);
    thread_set_entry(thread, k32_image_user_code_address(USER_STARTUP_START),
                     thread->stack_base + thread->stack_size);

    thread_run(thread);

    process_state.running = false;

    if (process_state.faulted) {
        return ProcessFaulted;
    }

    return process_state.failed ? ProcessFailed : ProcessExited;
}

ProcessEntryState process_entry_state(void)
{
    return process_entry;
}

uint32_t process_exit_code(void)
{
    return process_state.exit_code;
}

void process_exit(uint32_t code)
{
    if (!process_state.running) {
        panic("ExitProcess called with no process running");
    }

    process_state.exit_code = code;

    /*
     * Every DLL hears the process end before its output is flushed, since a
     * detach may still write. The detaches are the program's code, so the
     * thread leaves ExitProcess for the startup code's detach loop, which
     * makes the calls and then comes back through process_detached. One that
     * calls ExitProcess itself ends the process there, without starting the
     * detach again (ADR-044).
     */
    if (!process_state.detaching) {
        process_state.detaching = true;
        startup_detach_len = 0;
        modules_detach(&process_module_registry, record_detach);

        if (startup_detach_len > 0) {
            TrapFrame *frame = syscall_frame();

            if (frame == NULL) {
                panic("ExitProcess called outside the syscall gate");
            }

            put_startup_word(USER_STARTUP_DETACH_COUNT, startup_detach_len);
            frame->eip = k32_image_user_code_address(USER_STARTUP_DETACH);
            frame->eflags &= ~TRAP_FRAME_EFLAGS_DIRECTION;

            return;
        }
    }

    process_detached();
}

__attribute__((noreturn)) void process_detached(void)
{
    if (!process_state.running) {
        panic("a process ended with no process running");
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

/* The process is the only one there is until process objects exist (TG15). */
#define PROCESS_ID 1U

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
    serial_write_dec(PROCESS_ID);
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
    serial_write_dec(PROCESS_ID);
    serial_write(" reason=exception code=");
    serial_write_hex8(code);
    serial_putc('\n');

    if (!process_state.running) {
        panic("a ring 3 exception was raised with no process running");
    }

    process_state.exit_code = code;
    process_state.faulted = true;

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
