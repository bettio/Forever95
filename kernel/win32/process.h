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
#include "file_path.h"
#include "format.h"
#include "global_memory.h"
#include "heap.h"
#include "modules.h"
#include "phys.h"
#include "process_pool.h"
#include "regions.h"
#include "thread.h"
#include "thread_pool.h"
#include "user_access.h"
#include "vm.h"

/* Split out of the process so that no caller needs all of it (ADR-064). */
typedef struct ProcessHandles ProcessHandles;
typedef struct TlsSlots TlsSlots;
typedef struct ProcessEnv ProcessEnv;
typedef struct LdtTable LdtTable;
typedef struct VmHostProgram VmHostProgram;
#ifdef CONFIG_VM86
typedef struct Vm86Low Vm86Low;
#endif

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
 * @param allocator Where the process itself, its reservations, directory and
 *        tables are claimed from
 * @param image_name The executable's file name, which its path and command
 *        line are made from
 * @param arguments What follows the path on its command line, possibly empty
 * @param command_line The whole command line as a program gave it, which
 *        replaces the one the name and arguments make, or NULL
 * @param[out] process_out Receives the process
 * @return ProcessCreateOk, or what was missing
 */
process_create_error_t process_create(PhysAllocator *allocator, const char *image_name,
                                      const char *arguments, const char *command_line,
                                      Win32Process **process_out);

/**
 * @brief Make a new process for a native component, with an empty space
 *
 * As process_create, but for no Win32 program (ADR-176): the space has
 * nothing placed in it, since the component's own page takes the address
 * where a program's parameters go. The process is loaded.
 *
 * @param name What the component is called, which names the process too
 */
process_create_error_t process_create_component(PhysAllocator *allocator, const char *name,
                                                Win32Process **process_out);

/**
 * @brief The component a process is (ADR-176), or NULL for a Win32 program
 */
struct Component *process_component(const Win32Process *process);

/**
 * @brief Say which component a process is, or NULL as its entry is given back
 */
void process_set_component(Win32Process *process, struct Component *component);

struct TssPorts;

/**
 * @brief The ports a component may reach, as tss_set_io_ports takes them, or
 *        NULL for none (ADR-193, ADR-571)
 */
const struct TssPorts *process_io_ports(const Win32Process *process);

void process_set_io_ports(Win32Process *process, const struct TssPorts *ports);

/**
 * @brief Give back everything a process holds, and its slot
 *
 * What its handles named first, then its threads, with everything they own,
 * then its address space. A thread another process's table still names
 * stays, ended, and so does the slot while any handle names the process or
 * such a thread is left. The kernel's directory is loaded afterwards, and the
 * process is no longer the current one. Its PID never names another process.
 *
 * @return How many pages were still mapped in its space, which a clean
 *         teardown leaves at zero
 */
size_t process_reap(Win32Process *process);

/**
 * @brief The running process a PID names, or NULL
 */
Win32Process *process_find_running(uint32_t pid);

/**
 * @brief Mark a process as one a program started, which the kernel collects
 *        itself once it has ended (ADR-168)
 */
void process_set_program_made(Win32Process *process);

/**
 * @brief Remember which process started this one, for Toolhelp's snapshot
 */
void process_set_parent(Win32Process *process, const Win32Process *parent);

struct FileObject;

/* The program's file and each static DLL's: the program and PE_MAX_IMPORT_DLLS more. */
#define PROCESS_FILES_KEPT 17U

/**
 * @brief Keep a file open for as long as the process runs: its program's or a static DLL's
 *
 * The process's end gives each back before anything waiting for it wakes,
 * so that a parent can delete the program's file as soon as its wait
 * returns (Q70FIO busy, ADR-200).
 *
 * @return false when the process keeps as many as it can already
 */
bool process_keep_file(Win32Process *process, struct FileObject *file);

/**
 * @brief Where the module in a slot came from: its full path, or NULL for none
 *
 * Set as each slot takes a module, so a slot taken again never keeps another's.
 *
 * @param path Every name long, in capitals: what the module is called (Q73NAME)
 * @param short_path Every name short, which GetModuleHandleA answers to as well
 */
void process_set_module_path(Win32Process *process, size_t slot, const char *path,
                             const char *short_path);

/**
 * @brief The full path of the module in a slot, "" for a module of the boot's catalog
 */
const char *process_module_path(const Win32Process *process, size_t slot);

/**
 * @brief The same path with every name short, "" for a module of the boot's catalog
 */
const char *process_module_short_path(const Win32Process *process, size_t slot);

/**
 * @brief Keep a module's file open while the module is loaded (Q73NAME use)
 *
 * The slot's earlier one, if any, is given back first.
 */
void process_keep_module_file(Win32Process *process, size_t slot, struct FileObject *file);

/**
 * @brief Give back the file a module's slot kept, as the module is unloaded
 */
void process_drop_module_file(Win32Process *process, size_t slot);

/**
 * @brief Release every process a program started that has ended and has none
 *        of its threads on the CPU, and free each slot nothing names
 *
 * The space loaded before is loaded again, the running thread's, or the
 * kernel's in the controller.
 */
void process_collect(void);

/**
 * @brief What runs as a thread goes back to ring 3: collection, the work left
 *        for such a point, the scheduler's preemption, then the frame made one
 *        it can return with
 */
void process_return_to_user(TrapFrame *frame);

/**
 * @brief A thread kept for a handle has gone: its process's slot may go too
 */
void process_thread_gone(Win32Process *process);

/**
 * @brief End a process none of whose threads is the running one, as
 *        TerminateProcess does: no DLL hears of it
 *
 * @param code Its exit code; every thread of it ends with 0xFFFFFFFF
 */
void process_terminate(Win32Process *process, uint32_t code);

/**
 * @brief End every process still running but one, as TerminateProcess does,
 *        leaving their collection to the next return to ring 3
 *
 * @param keep The process that goes on, if any
 */
void process_terminate_others(const Win32Process *keep);

/**
 * @brief End every process still running but one, and collect each a program
 *        started, as a run ends
 *
 * @param keep The process the controller reaps itself, or NULL
 */
void process_end_others(const Win32Process *keep);

/**
 * @brief process_end_others, components aside: a test's boot services run on (ADR-403)
 */
void process_end_others_but_components(const Win32Process *keep);

/**
 * @brief End the session's processes, as ExitWindowsEx ends them (ADR-203)
 *
 * Every running process ends with code 0 but @p init, the process showing
 * init's console, the native components and @p caller, which ends itself.
 * Nothing is collected: the caller is still running.
 *
 * @param init Init's process, or NULL in a kernel with none
 */
void process_end_session(const Win32Process *init, const Win32Process *caller);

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
 * @brief How many processes have not ended yet
 */
size_t process_running_count(void);

/* What Toolhelp's snapshot keeps of a running program (ADR-232). */
typedef struct
{
    uint32_t pid;
    uint32_t parent_pid;
    uint32_t threads;
    uint32_t priority_class;
    uint32_t image_base;
    char path[FILE_PATH_MAX];
} ProcessFacts;

/**
 * @brief The running programs, components left out, in the pool's order
 *
 * @param facts Where each program's facts go
 * @param capacity How many fit there
 * @return How many were written
 */
size_t process_list_programs(ProcessFacts *facts, size_t capacity);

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
 * Windows 4.0, which is 95, as process_made_for gives it: USER32 gives a
 * program made for an older one Windows 3.x's ways in places.
 */
#define WINDOWS_4_0 0x00040000U

/**
 * @brief The Windows a process's program was made for, its major number in
 *        the high word: its executable's subsystem version, or what a 16-bit
 *        program's own header says (ADR-829)
 */
uint32_t process_made_for(Win32Process *process);

/**
 * @brief The process hosts a 16-bit program that was made for @p version, 0
 *        where its header does not say
 */
void process_set_made_for(Win32Process *process, uint32_t version);

/**
 * @brief The same of the module a window or a class names as its instance:
 *        a DLL's own, or the program's for no instance (Q121BAR) and for one
 *        that is no module here, as a 16-bit library's is not
 */
uint32_t process_instance_made_for(Win32Process *process, uint32_t instance);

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
 * @brief The process's own descriptor table, empty until it asks for one (ADR-267)
 */
LdtTable *process_ldt(Win32Process *process);

#ifdef CONFIG_GUI
/* What the shell keeps of a process (ADR-663). */
typedef struct
{
    /* The desktop's folder, one object while the process runs; 0 until it is asked for. */
    uint32_t desktop;
    /* The methods not built that it has called, a bit each, for the log to name each once. */
    uint32_t stubs_called;
} ProcessShell;

ProcessShell *process_shell(Win32Process *process);

/**
 * @brief How often the process's threads have looked for a message, or begun to
 *        wait for one: WaitForInputIdle ends as this changes
 */
uint32_t *process_input_looks(Win32Process *process);
#endif

/**
 * @brief The program the process was started to host, none for any other (ADR-269)
 */
VmHostProgram *process_vm_host_program(Win32Process *process);

#ifdef CONFIG_VM86
/**
 * @brief The process's own low megabyte, none until it asks (ADR-271)
 */
Vm86Low *process_vm86_low(Win32Process *process);
#endif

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
 * @brief A process's heap, with no segment until process_heap_create made it
 */
Heap *process_heap_of(Win32Process *process);

/**
 * @brief The running process's heap, or NULL when there is no such process or
 * it has no heap
 */
Heap *process_heap(void);

/**
 * @brief Reserve a process's heap as Windows 95 does, after its image and
 * static DLLs and before its stack: what the EXE's header asks for plus
 * 64 KiB, with the header's commit committed (ADR-099)
 *
 * Controller code, so it names its process.
 *
 * @return false when the space has no room for it
 */
bool process_heap_create(Win32Process *process);

/**
 * @brief The running process's heap handle, its first segment's base, or 0
 */
uint32_t process_heap_handle(void);

/**
 * @brief The console the running process is attached to, or NULL
 */
struct Console *process_console(void);

/**
 * @brief The console a process is attached to, or NULL
 */
struct Console *process_console_of(const Win32Process *process);

/**
 * @brief Attach a process to a console, which it then shares
 */
void process_join_console(Win32Process *process, struct Console *console);

/**
 * @brief Attach the view the kernel started to the console it draws
 *
 * A viewer reaches the console as a client does, but is not one: it keeps
 * the console from being used again, not from ending (ADR-171).
 */
void process_view_console(Win32Process *view, struct Console *console);

/**
 * @brief How a process got its console (SYSCALL_CONSOLE_ORIGIN, ADR-272)
 *
 * Its own console is the one made for it, at its start or by AllocConsole;
 * a console's viewer has none, since it is no client of the console it draws.
 */
uint32_t process_console_origin(const Win32Process *process);

/**
 * @brief Detach a process from its console, if it has one; its last process ends it
 */
void process_leave_console(Win32Process *process);

/* How many control handlers a process keeps (PROVISIONAL: Windows 95's limit is unmeasured). */
#define PROCESS_CTRL_HANDLERS 16U

/**
 * @brief Keep a control handler for the running process, after those it has
 *
 * @return false when it already keeps PROCESS_CTRL_HANDLERS
 */
bool process_add_ctrl_handler(uint32_t handler);

/**
 * @brief A process's control handlers, oldest first
 *
 * @param handlers_out PROCESS_CTRL_HANDLERS entries
 * @return How many there are
 */
uint32_t process_ctrl_handlers_of(const Win32Process *process, uint32_t *handlers_out);

/**
 * @brief Whether the running process ignores Ctrl+C, as SetConsoleCtrlHandler(NULL, ...) says
 */
void process_set_ctrl_c_ignored(bool ignored);

bool process_ctrl_c_ignored_of(const Win32Process *process);

#define PROCESS_CTRL_C_EVENT 0U
#define PROCESS_CTRL_BREAK_EVENT 1U
#define PROCESS_CTRL_CLOSE_EVENT 2U

/**
 * @brief Hand a control event to the processes attached to a console
 *
 * Each gets a thread that calls its handlers, newest first, and ends the
 * process when none takes the event; a process that ignores Ctrl+C gets
 * none for it, and one with no handler none for its window's close, which
 * leaves it running (Q65RISK).
 *
 * @param pid 0 for every process attached, or the one to reach
 * @return Whether any process attached was reached
 */
bool process_ctrl_event(const struct Console *console, uint32_t event, uint32_t pid);

/**
 * @brief A child ignores Ctrl+C if its parent does (PROVISIONAL: NT's rule)
 */
void process_inherit_ctrl_c(Win32Process *child, const Win32Process *parent);

/**
 * @brief Keep the running process's error mode and answer the one before
 */
uint32_t process_swap_error_mode(uint32_t mode);

/**
 * @brief Keep the running process's unhandled exception filter and answer
 * the one before
 *
 * Only kept: nothing calls it, since an exception in a program ends it
 * without looking for handlers (ADR-058).
 */
uint32_t process_swap_exception_filter(uint32_t filter);

/**
 * @brief See that the running process's table of critical sections has an entry (USER_SECTIONS)
 *
 * @return false when the table does not reach so far, or there is no memory
 */
bool process_reach_section(uint32_t index);

/**
 * @brief SetErrorMode's mode in the current process
 */
uint32_t process_error_mode(void);

/**
 * @brief Give a process the mode SetErrorMode would have given it
 */
void process_set_error_mode_of(Win32Process *process, uint32_t mode);

/* The directory a process starts in when nothing names another (ADR-179). */
#define PROCESS_FIRST_DIRECTORY "C:\\"

/**
 * @brief The running process's current directory: a full path as
 *        file_path_full makes one, with no trailing '\\' unless it is a root
 */
const char *process_current_directory(void);

/**
 * @brief Any process's current directory
 */
const char *process_current_directory_of(const Win32Process *process);

/**
 * @brief Make a full path a process's current directory
 */
void process_set_current_directory_of(Win32Process *process, const char *path);

/**
 * @brief Start a process in a directory, a full path: its current one, and
 *        the one it keeps for names relative to that drive
 */
void process_start_in_directory(Win32Process *process, const char *path);

/**
 * @brief Start a process in a directory, a full path, keeping another for
 *        names relative to the other drives
 *
 * Q77DRV kid: a child started in D:\Q77\SUB took its parent's C: directory
 * for C:X, and D:'s root once it had left D:, its parent's current directory
 * being on C:. PROVISIONAL: its parent's current and start directories were
 * one in every trace.
 */
void process_start_in_directories(Win32Process *process, const char *current, const char *started);

/**
 * @brief The full path of a name, as the running process resolves it
 *        (file_path_full_from, from its current directory and the one it
 *        started in)
 *
 * @param out FILE_PATH_MAX bytes
 */
file_path_error_t process_path_full(const char *name, char *out, int32_t *part_out);

/**
 * @brief The same, into a buffer of size bytes
 */
file_path_error_t process_path_full_sized(const char *name, char *out, uint32_t size,
                                          int32_t *part_out);

/**
 * @brief Whether a running program's current directory is this full path, in any case
 */
bool process_any_current_directory(const char *path);

/* How many heaps of HeapCreate's one process may hold at once. */
#define PROCESS_PRIVATE_HEAPS 8U

/*
 * The exit code of a process an exception ended, whatever the exception:
 * Windows 95 gave it to Q42SYS's child that called DebugBreak and to Q17BAD's
 * child whose heap was written over, both with the fault box off.
 */
#define PROCESS_ABNORMAL_EXIT_CODE 0xFFFFFFFFU

/**
 * @brief One of a process's private heap slots, with no segment while free
 */
Heap *process_private_heap_of(Win32Process *process, uint32_t index);

/**
 * @brief Make a private heap for the running process, as HeapCreate does
 *
 * @param initial Bytes to commit at once
 * @param maximum The heap's whole size, or 0 for a heap that grows
 * @return the heap's handle, its first segment's base, or 0 when no slot or
 *         no room is left
 */
uint32_t process_heap_create_private(uint32_t initial, uint32_t maximum);

/**
 * @brief The running process's heap a handle names: the process heap or a
 * live private one, else NULL
 */
Heap *process_heap_named(uint32_t handle);

/**
 * @brief Give a private heap's memory back and free its slot
 *
 * @return false when the handle names no private heap of the running process
 */
bool process_heap_destroy_private(uint32_t handle);

/**
 * @brief A process's Global and Local memory, not ready until first used
 */
GlobalMemory *process_global_memory_of(Win32Process *process);

/**
 * @brief The running process's Global and Local memory, made on first use
 *
 * @return NULL when there is no running process or no room for its heap
 */
GlobalMemory *process_global_memory(void);

/**
 * @brief Whether the program may read a range it handed the kernel
 *
 * user_range_readable against the program's own space; false when there is
 * no space. A pre-check only, for a call that has to refuse before it does
 * anything: it never makes the pointer safe to follow (process_copy_in).
 */
bool process_user_readable(const void *pointer, uint32_t size);

/**
 * @brief Whether the program may write a range it handed the kernel
 *
 * A pre-check only, as process_user_readable (process_copy_out).
 */
bool process_user_writable(const void *pointer, uint32_t size);

/**
 * @brief Whether the program may read a string it handed the kernel
 *
 * user_string_readable against the program's own space: up to the string's
 * terminator or max bytes, whichever comes first. A pre-check only, as
 * process_user_readable.
 */
bool process_user_string_readable(const char *pointer, uint32_t max);

/**
 * @brief How long a string the program handed the kernel is
 *
 * @see user_string_length
 */
bool process_user_string_length(const char *pointer, uint32_t most, uint32_t *length_out);

/**
 * @brief Copy a range the program handed the kernel into kernel memory
 *
 * The one way a body reads program memory: it works on the copy, never on the
 * program's pointer, so what it uses cannot change under it across a block or
 * a call back into the program.
 *
 * @return false, having copied nothing, when the program could not read it
 */
bool process_copy_in(void *dest, const void *pointer, uint32_t size);

/**
 * @brief Copy kernel memory into a range the program handed the kernel
 *
 * The one way a body writes program memory. The range is checked again here,
 * whatever was checked before, because anything may have happened to it since.
 *
 * @return false, having written nothing, when the program could not write it
 */
bool process_copy_out(void *pointer, const void *src, uint32_t size);

/* The most arguments process_call_user passes: DllMain's three, or a WndProc's four. */
#define PROCESS_CALL_USER_ARGUMENTS 8

/* The text buffer WM_GETTEXT is sent with, and the longest text passed so. */
#define PROCESS_CALL_USER_PAYLOAD 256U

/*
 * The largest structure process_call_user_with places on the program's stack:
 * EnumFontFamiliesExA's ENUMLOGFONTEXA and NEWTEXTMETRICEXA take 284 bytes.
 */
#define PROCESS_CALL_USER_PAYLOAD_MAX 512U

/**
 * @brief Call a __stdcall function of the program from inside the gate
 *
 * The call runs in ring 3 on the program's own stack, below where it entered
 * the gate, and may enter the gate again. Anything the kernel read from the
 * program before the call has to be copied in by then, and anything it will
 * write afterwards checked again (ADR-065).
 *
 * @param eip Where to call
 * @param arguments What to pass, first argument first
 * @param count How many, at most PROCESS_CALL_USER_ARGUMENTS
 * @param[out] result_out Receives EAX as the function returned it
 * @return false when the thread is already as deep in such calls as it can go
 */
bool process_call_user(uint32_t eip, const uint32_t *arguments, size_t count, uint32_t *result_out);

/**
 * @brief Call a __stdcall function of the program, passing it a structure
 *
 * As process_call_user, with payload copied onto the program's stack above
 * the arguments first: argument payload_argument is replaced by the address
 * the program sees it at. The copy is the caller's to read back, through that
 * address, until it next calls into the program (documents/02 §13).
 *
 * @param payload The structure, at most PROCESS_CALL_USER_PAYLOAD_MAX bytes
 * @param payload_size Its size
 * @param payload_argument Which argument becomes its address
 * @param[out] payload_address_out Receives that address, or may be NULL
 */
bool process_call_user_with(uint32_t eip, const uint32_t *arguments, size_t count,
                            const void *payload, uint32_t payload_size, size_t payload_argument,
                            uint32_t *payload_address_out, uint32_t *result_out);

/**
 * @brief Where the next process_call_user_with from this syscall will put a
 *        payload of @p payload_size bytes
 *
 * A payload that points into itself, such as a CREATESTRUCTA and the
 * strings it names, is laid out for this address before the call.
 */
uint32_t process_call_user_payload_address(uint32_t payload_size);

/**
 * @brief Copy a string the program handed the kernel
 *
 * @see user_copy_string
 */
user_access_result_t process_user_string(char *dest, size_t dest_size, const char *pointer);

/**
 * @brief Copy a UTF-16 string the program handed the kernel, as the ANSI code page has it
 *
 * What the code page lacks is '?'.
 *
 * @param[out] dest Receives the string, terminated, cut where it is too long
 * @param dest_size Size of dest, terminator included; at least 1
 */
user_access_result_t process_user_wide_string(char *dest, size_t dest_size,
                                              const uint16_t *pointer);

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
pe_error_t process_load_library(const char *name, bool fresh, uint32_t *handle_out);

/**
 * @brief Load a DLL or program as data (modules_load_data)
 *
 * @param[out] handle_out Receives its load base
 */
pe_error_t process_load_data(const char *name, uint32_t *handle_out);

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
 * @brief The address the image was mapped at, or 0 before it was mapped
 */
uint32_t process_image_base(void);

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
 * @brief End the current process as one the system stopped, its reason said already
 *
 * What process_abort does once it has printed its line, for a caller that
 * reports in words of its own, such as a component's refused call.
 */
__attribute__((noreturn)) void process_stop(void);

/**
 * @brief End the current process, a component's, as one that did what it had to
 *
 * Its code is 0, and nothing is detached, since a component has no DLLs.
 */
__attribute__((noreturn)) void process_finish(void);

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
 * @brief Create a program's child's primary thread, without making it current
 *
 * The child is built inside its parent's call, whose thread stays the one
 * running; the scheduler starts the child's thread later.
 *
 * @param process The child being built, whose directory is loaded
 * @return ThreadOk, or why nothing was created
 */
thread_error_t process_create_child_thread(Win32Process *process);

/**
 * @brief Give a component's process its one thread, with a stack of stack_size
 *
 * As a child's, it is not made current; the process's directory is loaded.
 */
thread_error_t process_create_component_thread(Win32Process *process, uint32_t stack_size);

/**
 * @brief Start a child whose thread is held until a ResumeThread
 */
void process_queue_held(Win32Process *process);

/**
 * @brief The current process's handles
 */
ProcessHandles *process_handles(void);

/**
 * @brief A process's handles
 */
ProcessHandles *process_handles_of(Win32Process *process);

/**
 * @brief Which TLS slots the current process has given out
 */
TlsSlots *process_tls(void);

/**
 * @brief The current process's command line, module path and startup info
 */
const ProcessEnv *process_env(void);

/**
 * @brief A process's name, command line and start, for the one building it
 */
ProcessEnv *process_env_of(Win32Process *process);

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
 * @brief Make a component's thread wait for the CPU, entered at entry
 *
 * As process_queue, but entered at the image's own entry point on the top of
 * its stack, with no startup code and no startup block (ADR-176).
 */
void process_queue_component(Win32Process *process, uint32_t entry);

/**
 * @brief What a thread of a program reserves for its stack
 *
 * @param asked What CreateThread was given; 0 for what the program's header asks for
 * @return Bytes, a whole number of REGIONS_GRANULARITY
 */
uint32_t process_stack_size(const Win32Process *process, uint32_t asked);

/**
 * @brief Give a program a page of a stack of its that a call has to reach (user_access_ask)
 */
bool process_give_page(const VmSpace *space, uint32_t page);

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
 * @brief The class SetPriorityClass last gave a process, NORMAL_PRIORITY_CLASS
 *        until then
 */
uint32_t process_priority_class(const Win32Process *process);

/**
 * @brief Keep a process's priority class, which nothing schedules by (ADR-207)
 */
void process_set_priority_class(Win32Process *process, uint32_t priority_class);

/**
 * @brief The exception that ended the current process, or 0
 *
 * Only the kernel's report and its tests read it. A program asking for the
 * exit code reads PROCESS_ABNORMAL_EXIT_CODE instead.
 */
uint32_t process_exception_code(void);

/**
 * @brief Count one more handle naming a process, in whichever table it is
 */
void process_hold(Win32Process *process);

/**
 * @brief Count one handle fewer naming a process
 */
void process_drop(Win32Process *process);

/**
 * @brief How many handles name a process
 */
uint32_t process_references(const Win32Process *process);

/**
 * @brief Whether a process has been started and has not ended
 */
bool process_running(const Win32Process *process);

/**
 * @brief The queue of threads waiting for a process to end
 */
WaitQueue *process_ended_queue(Win32Process *process);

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
 * @brief Terminate the process with the session that it ended: none of its
 *        DLLs hears of it, as none of any other's does (Q121END, a shut down)
 */
__attribute__((noreturn)) void process_exit_with_session(void);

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
 * @brief End a thread, of any process, as TerminateThread does: no DLL hears
 *        of it, and it is over once it has had its turn
 *
 * The last thread of a process ends the process with its code. Returns
 * unless the thread is the running one; one that has ended keeps its code.
 */
void process_terminate_thread(Thread *thread, uint32_t code);

/**
 * @brief Hand an exception the program's code raised in ring 3 to its frames
 *
 * The program's own failure, not the kernel's: the fault is reported with
 * USER_EXCEPTION: (protected-runtime spec section 15.2) and handed to the
 * program's frames as Windows 95 hands it (ADR-265), the frame sent on to
 * KERNEL32's dispatch. A native component, or a stack that cannot take the
 * record, ends the process with PROCESS_EXIT: as before, the exception code
 * its status, and the kernel carries on.
 *
 * @param frame The frame the exception arrived with, sent on when delivered
 * @param cr2 The faulting address, for a page fault
 */
void process_fault(TrapFrame *frame, uint32_t cr2);

/**
 * @brief End the process for an exception it raised itself (RaiseException)
 *
 * Reported and ended like a fault, with the raised code as the status. The
 * program's own handlers have been asked before, and none has taken it.
 *
 * @param code The exception code the program raised
 */
__attribute__((noreturn)) void process_raise(uint32_t code);

/**
 * @brief End the process for an exception no frame took (0xF023)
 *
 * As process_raise(), with -1 as the status, which a process has on Windows 95
 * that an exception ended; a fault that was delivered already had its
 * USER_EXCEPTION: line, so its record is not reported again.
 *
 * @param code The exception's code
 * @param record Where the exception's record is in the program's memory
 */
__attribute__((noreturn)) void process_end_unhandled(uint32_t code, uint32_t record);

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

/**
 * @brief Log that a system DLL of our own reached one of its stubs
 *
 * Prints `DLL_STUB: <name>`, the name read from the program's memory at
 * @p name_address (ADR-251), each character outside printable ASCII as `?`;
 * a name it cannot read prints as unreadable.
 */
void process_report_stub(uint32_t name_address);

/**
 * @brief The same line for a method a system DLL of the kernel's does not build
 */
void process_log_stub(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_H_ */
