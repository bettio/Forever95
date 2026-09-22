/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROCESS_H_
#define _PROCESS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "address_space.h"
#include "app_load.h"
#include "execution_context.h"
#include "format.h"
#include "handles.h"
#include "modules.h"
#include "phys.h"
#include "process_pool.h"
#include "regions.h"
#include "thread.h"
#include "thread_pool.h"
#include "user_access.h"
#include "vm.h"

/*
 * The reservation holding the command line and environment block, just below
 * the thread blocks at the top of the private arena (ADR-057).
 */
#define PROCESS_PARAMETERS_BASE 0x7FFD0000U
#define PROCESS_PARAMETERS_SIZE 0x00010000U

/*
 * Its first page: the command line at the start, and the environment block in
 * the rest of the page.
 */
#define PROCESS_COMMAND_LINE_SIZE 128U
#define PROCESS_ENVIRONMENT_SIZE (VM_PAGE_SIZE - PROCESS_COMMAND_LINE_SIZE)

typedef enum
{
    ProcessExited,
    ProcessFailed,
    ProcessFaulted,
    ProcessParked,
    ProcessStalled
} process_outcome_t;

typedef enum
{
    ProcessCreateOk,
    ProcessCreatePoolFull,
    ProcessCreateNoMemory,
    ProcessCreateBadName
} process_create_error_t;

/**
 * @brief Make a new process, with an empty address space of its own, current
 *
 * The process gets a slot and a PID from the pool, the three standard handles
 * over devices of its own, and a space with its command line and environment
 * placed and nothing else: the image and its DLLs are mapped into it next,
 * with it loaded, since each DLL is registered as it arrives (ADR-054).
 *
 * @param allocator Where the process's reservations, directory and tables
 *        are claimed from
 * @param image_name The executable's file name, which its path and command
 *        line are made from
 * @param[out] process_out Receives the process
 * @return ProcessCreateOk, or what was missing
 */
process_create_error_t process_create(PhysAllocator *allocator, const char *image_name,
                                      Win32Process **process_out);

/**
 * @brief Give back everything a process holds, and its slot
 *
 * Its threads first, with everything they own, then its address space. The
 * kernel's directory is loaded afterwards, and the process is no longer the
 * current one. Its PID never names another process.
 *
 * @return How many pages were still mapped in its space, which a clean
 *         teardown leaves at zero
 */
size_t process_reap(Win32Process *process);

/**
 * @brief A process's page directory, for loading it; NULL once it is reaped
 */
VmSpace *process_vm_space(Win32Process *process);

/**
 * @brief A process's PID, which no other process has had in this boot
 */
uint32_t process_id(const Win32Process *process);

/**
 * @brief How many processes exist, whatever state they are in
 */
size_t process_count(void);

/**
 * @brief Give the program's standard input something to read
 *
 * Without it, stdin is an input that has already ended. The bytes are not
 * copied and have to stay where they are for as long as the program runs.
 *
 * @param process A process that has not started
 * @param bytes The input, in the order the program will read it
 * @param length How many bytes there are
 */
void process_set_input(Win32Process *process, const uint8_t *bytes, uint32_t length);

/**
 * @brief Resolve one of the standard handle selectors
 *
 * @param selector STD_INPUT_HANDLE, STD_OUTPUT_HANDLE or STD_ERROR_HANDLE, as
 *        an application passed it and so trusted for nothing
 * @param handle_out Receives the handle value
 * @return Whether the selector named a standard stream
 */
bool process_std_handle(uint32_t selector, uint32_t *handle_out);

/**
 * @brief Point one of the standard selectors at a different handle value
 *
 * The value is stored as given, as Win32 does: a program may park anything
 * there, and only a later use of it is judged (ADR-039).
 *
 * @param selector STD_INPUT_HANDLE, STD_OUTPUT_HANDLE or STD_ERROR_HANDLE, as
 *        an application passed it and so trusted for nothing
 * @param handle The value GetStdHandle will return for it from now on
 * @return Whether the selector named a standard stream
 */
bool process_set_std_handle(uint32_t selector, uint32_t handle);

/**
 * @brief Stop a handle value from naming anything
 *
 * The device behind it stays: stdout and stderr share one, and the process
 * owns it rather than the handle. A standard selector that held the value
 * keeps holding it, now naming nothing (ADR-039). A thread loses the hold the
 * handle had on it.
 *
 * @param handle Value as received, trusted for nothing
 * @return Whether the value named a live object
 */
bool process_close_handle(uint32_t handle);

/**
 * @brief Resolve a handle value an application passed in
 *
 * @param handle Value as received, trusted for nothing
 * @return The entry, or NULL when the value names no live object
 */
const Win32HandleEntry *process_find_handle(uint32_t handle);

/**
 * @brief Resolve a handle value that has to name a character device
 *
 * For the calls that read, write or flush: the object behind any other kind
 * of handle is not a device, and must never be used as one.
 *
 * @param handle Value as received, trusted for nothing
 * @return The entry, or NULL when the value names no live device
 */
const Win32HandleEntry *process_find_device(uint32_t handle);

/**
 * @brief Resolve a handle value that has to name a thread
 *
 * @param handle Value as received, trusted for nothing
 * @return The thread, or NULL when the value names no thread
 */
Thread *process_find_thread(uint32_t handle);

/**
 * @brief Name an object with a new handle
 *
 * @param type What the object is
 * @param object The object
 * @return The handle, or WIN32_HANDLE_NONE when the table is full
 */
uint32_t process_add_handle(win32_handle_type_t type, void *object);

/**
 * @brief Give out the lowest free TLS slot of the current process
 *
 * The slot reads zero in every thread of the process from then on, whatever
 * a thread stored there while it was last given out.
 *
 * @param[out] slot_out Receives the slot
 * @return false when every slot is given out
 */
bool process_tls_alloc(uint32_t *slot_out);

/**
 * @brief Whether a TLS slot of the current process is given out
 *
 * @param slot Value as received, trusted for nothing
 */
bool process_tls_allocated(uint32_t slot);

/**
 * @brief Take a TLS slot of the current process back
 *
 * @param slot Value as received, trusted for nothing
 * @return false when the slot was not given out
 */
bool process_tls_free(uint32_t slot);

/*
 * The accessors without a process argument are for the current process
 * (process_current), and all but process_space panic without one. The _of
 * forms are for the controller, which has no thread of its own and names the
 * process it works on (ADR-064).
 */

/**
 * @brief Where the loader put the current process's executable
 */
LoadedImage *process_loaded_image(void);

/**
 * @brief Where the loader put a process's executable
 */
LoadedImage *process_loaded_image_of(Win32Process *process);

/**
 * @brief What the current process's executable imported
 */
PeImportSummary *process_import_summary(void);

/**
 * @brief What a process's executable imported
 */
PeImportSummary *process_import_summary_of(Win32Process *process);

/**
 * @brief The program's page directory, or NULL when there is none
 */
VmSpace *process_space(void);

/**
 * @brief Any process's page directory, whether or not it is the loaded one
 *
 * For reading a process's memory through its own tables (user_copy_from)
 * without making it current. NULL once it has been reaped.
 */
const VmSpace *process_space_of(const Win32Process *process);

/**
 * @brief The program's private arena: its region map, directory and frames
 */
AddressSpace *process_address_space(void);

/**
 * @brief A process's private arena
 */
AddressSpace *process_address_space_of(Win32Process *process);

/**
 * @brief Whether the program may read a range it handed the kernel
 *
 * user_range_readable against the program's own space; false when there is
 * no space.
 */
bool process_user_readable(const void *pointer, uint32_t size);

/**
 * @brief Whether the program may write a range it handed the kernel
 */
bool process_user_writable(const void *pointer, uint32_t size);

/**
 * @brief Copy a string the program handed the kernel
 *
 * @see user_copy_string
 */
user_access_result_t process_user_string(char *dest, size_t dest_size, const char *pointer);

/**
 * @brief Record where the program's image is
 *
 * GetModuleFileNameA accepts the image base as a name for the running
 * executable, so the process has to know where the image went. That is not
 * known until the image is placed, which is after the rest of the process state
 * exists. The loader has made it a region of the address space already, so
 * VirtualAlloc can never hand out memory the program is running in (ADR-011,
 * ADR-054).
 *
 * @param process The process being built
 * @param image Where the image was placed
 */
void process_set_image(Win32Process *process, PhysRange image);

/**
 * @brief Load a DLL at the program's request, and attach what that brought in
 *
 * The DllMain calls pass a NULL lpReserved, which is how a DLL tells a load
 * the program asked for from one that came with it (ADR-044).
 *
 * @param name The name LoadLibraryA was given
 * @param[out] handle_out Receives the module's handle
 * @return PeOk, or what stopped the load, PeDllInitFailed included
 */
pe_error_t process_load_library(const char *name, uint32_t *handle_out);

/**
 * @brief Drop one of the program's references to a DLL
 *
 * @return false when no loaded DLL has that handle
 */
bool process_free_library(uint32_t handle);

/**
 * @brief The DLLs available to the process and the ones it has loaded
 */
ModuleRegistry *process_modules(void);

/**
 * @brief A process's DLL registry
 */
ModuleRegistry *process_modules_of(Win32Process *process);

/**
 * @brief The startup code's first call: the thread has arrived
 *
 * Records the state the thread arrived with, which the frame the call built
 * holds exactly, and announces the program.
 *
 * @param frame The frame of the startup code's first syscall
 */
void process_startup_entered(const TrapFrame *frame);

/**
 * @brief The startup code found a DllMain that refused to attach
 *
 * A process one of whose DLLs refused is not started (ADR-044). The DLL and
 * every one after it in the attach list count as never attached.
 *
 * @param index Its position in the startup block's attach list
 */
__attribute__((noreturn)) void process_attach_refused(uint32_t index);

/**
 * @brief End the process once every DLL has heard it end
 *
 * The startup code's detach loop calls this after the last DllMain returns.
 */
__attribute__((noreturn)) void process_detached(void);

/**
 * @brief The program's reservations and commitments
 */
RegionMap *process_memory(void);

/**
 * @brief The command line the program sees
 *
 * In the program's own memory, stable, and never freed while the space
 * lasts. Writable, because a program is entitled to parse it in place.
 */
char *process_command_line(void);

/**
 * @brief The path the running executable reports as its own
 */
const char *process_module_path(void);

/**
 * @brief The environment block, as NAME=VALUE entries ending in a second NUL
 *
 * In the program's own memory, beside the command line, where the program may
 * change it: PROCESS_ENVIRONMENT_SIZE bytes are its to use.
 */
char *process_environment(void);

/**
 * @brief The address the image was mapped at, or 0 before it was mapped
 */
uint32_t process_image_base(void);

/**
 * @brief Fill in a startup information block for the program
 *
 * @param info Block to fill, already known not to be NULL
 */
void process_startup_info(STARTUPINFOA *info);

/**
 * @brief End the process because the program did something it may not
 *
 * Emits "APP: fault <reason>" and ends the run as a failure. This exists
 * because paging is off: a program that hands a Win32 entry point a null
 * pointer would otherwise have it written to successfully, at address zero,
 * and the run would carry on looking healthy.
 *
 * @param reason Name of the entry point that was misused
 */
__attribute__((noreturn)) void process_abort(const char *reason);

/**
 * @brief Emit anything the application's output device is still holding
 *
 * Called on every path that ends the process, before the marker that reports
 * how it ended, so that a program's last unterminated line cannot appear in
 * the log after the report of its own termination.
 */
void process_flush_output(void);

/**
 * @brief Give a process the thread it starts on
 *
 * After its image and DLLs, so the stack takes the lowest free range left
 * (ADR-054). The process is ready to start from here. The thread becomes the
 * one thread_current names, but it is not running, so it does not make its
 * process current.
 *
 * @param process The process being built, whose directory is loaded
 * @return ThreadOk, or why nothing was created
 */
thread_error_t process_create_primary_thread(Win32Process *process);

/**
 * @brief The thread a process starts on, or NULL before it has one
 */
Thread *process_primary_thread(const Win32Process *process);

/**
 * @brief Run a ready process's program and come back when it has terminated
 *
 * The process becomes current and its space is loaded. Its primary thread is
 * entered through a trap frame built on its kernel stack, and starts in the
 * startup code on its own user stack, in ring 3, with FS on its thread block
 * and the direction flag clear. The startup code attaches the DLLs and enters
 * the program as a no-argument function. Nothing is built on the stack for
 * it: the CRT asks for its arguments through Win32 rather than finding them
 * there.
 *
 * @param process A process with a primary thread that has not run
 * @return ProcessExited, ProcessFaulted if it raised an exception,
 *         ProcessFailed if it was stopped, or ProcessParked if its thread
 *         handed the CPU back and waits to be resumed
 */
process_outcome_t process_start(Win32Process *process);

/**
 * @brief Make a ready process's primary thread wait for the CPU
 *
 * Everything process_start does before running it, except that the thread is
 * queued behind the others instead: it runs when scheduler_run reaches it,
 * or when another thread yields to it (ADR-060).
 *
 * @param process A process with a primary thread that has not run
 */
void process_queue(Win32Process *process);

/**
 * @brief Give a process another thread, which starts at start(argument)
 *
 * The thread is new and not queued. The process's space is loaded.
 *
 * @param process A process that has its primary thread
 * @param stack_size Bytes of user stack, a whole number of REGIONS_GRANULARITY
 * @param start The start routine, in the process's space
 * @param argument Its one argument
 * @param[out] thread_out Receives the thread
 * @return ThreadOk, or why nothing was created
 */
thread_error_t process_create_thread(Win32Process *process, uint32_t stack_size, uint32_t start,
                                     uint32_t argument, Thread **thread_out);

/**
 * @brief How a process that has stopped running did so
 *
 * @return ProcessExited, ProcessFaulted or ProcessFailed, or ProcessStalled
 *         if it never ended: every thread it has left is blocked, and
 *         nothing is left that could wake one
 */
process_outcome_t process_outcome(const Win32Process *process);

/**
 * @brief Carry on running a process whose thread parked
 *
 * The process becomes current again and its space is loaded, and its thread
 * returns from the gate entry it parked in.
 *
 * @return As process_start
 */
process_outcome_t process_resume(Win32Process *process);

/** What a thread arrived with, before its first instruction changed anything. */
typedef struct
{
    uint32_t esp;
    uint32_t eflags;
    uint32_t cs;
    uint32_t ss;
    uint32_t fs;
} ProcessEntryState;

/**
 * @brief What the current process's thread arrived with
 */
ProcessEntryState process_entry_state(void);

/**
 * @brief The status the process terminated with
 */
uint32_t process_exit_code(void);

/**
 * @brief The status a process terminated with
 */
uint32_t process_exit_code_of(const Win32Process *process);

/**
 * @brief Terminate the process with a status
 *
 * Called from inside the syscall gate. When DLLs have to hear the process end,
 * it returns, having sent the thread from the gate into the startup code's
 * detach loop; otherwise it does not return at all, and every frame between
 * the call and where the program was entered is abandoned.
 */
void process_exit(uint32_t code);

/**
 * @brief End the running thread with a status, and its process with it if
 *        no other thread of the process is left
 *
 * What ExitThread does, and what a start routine's return does: a Win32
 * process ends when its last thread does, with that thread's status. Called
 * from inside the syscall gate; returns only as process_exit does.
 */
void process_end_thread(uint32_t code);

/**
 * @brief End the process for an exception its code raised in ring 3
 *
 * The program's own failure, not the kernel's: the fault is reported with
 * USER_EXCEPTION: and PROCESS_EXIT: (protected-runtime spec section 15.2), the
 * process ends with the exception code as its status, and the kernel carries
 * on. No DLL hears about it, and no handler of the program's runs: SEH is
 * later work (section 15.4).
 *
 * @param frame The frame the exception arrived with
 * @param cr2 The faulting address, for a page fault
 */
__attribute__((noreturn)) void process_fault(const TrapFrame *frame, uint32_t cr2);

/**
 * @brief Report a Win32 entry point that exists only so images load
 *
 * Emits "K32_UNIMPLEMENTED: <name>" and ends the process as a failure. It
 * never returns as if the call had worked, because a caller that believed it
 * had would fail later and somewhere else.
 *
 * @param name Undecorated name of the entry point that was reached
 */
__attribute__((noreturn)) void process_unimplemented(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_H_ */
