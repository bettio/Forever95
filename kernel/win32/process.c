/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process.h"

#include "abi.h"
#include "atoms.h"
#include "char_device.h"
#include "codepage.h"
#include "component.h"
#include "console.h"
#include "cpu.h"
#include "file_object.h"
#include "file_path.h"
#include "fm.h"
#include "fpu.h"
#include "gdt.h"
#include "handle_table.h"
#include "idt.h"
#include "k32_image.h"
#include "k32_registry.h"
#include "kernel32.h"
#include "ldt_table.h"
#include "libk.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "process_env.h"
#include "scheduler.h"
#include "seh_fault.h"
#include "serial.h"
#include "shared_objects.h"
#include "shared_views.h"
#include "syscall.h"
#include "system_dlls.h"
#include "system_sounds.h"
#include "thread.h"
#include "tls.h"
#include "user_frame.h"
#include "user_startup.h"
#include "vm_host.h"
#include "volume.h"
#include "wait_queue.h"
#include "wave.h"

#ifdef CONFIG_GUI
#include "user32.h"
#endif

#ifdef CONFIG_VM86
#include "low.h"
#include "protected.h"
#include "run.h"
#endif

/*
 * Everything a program can observe of its process, and everything the kernel
 * keeps for it. The Win32 entry points that read it are reached through the
 * IAT with no argument of their own to carry a context (AVMCCS-A005), so they
 * reach the current process.
 */
struct Win32Process
{
    /* Its slot in the pool, and what this object's own frames go back to. */
    uint32_t slot;
    PhysAllocator *allocator;
    /* How many handles, in any process's table, name it. */
    uint32_t references;
    /* The threads waiting for it to end, which its end wakes. */
    WaitQueue ended;
    /*
     * Started by a program, so the kernel collects it once it has ended; the
     * controller reaps what it started itself, after reading it (ADR-168).
     */
    bool program_made;
    /* The process that started it, 0 for one the kernel did. */
    uint32_t parent_pid;
    /* Its threads, space and handles are gone; the slot stays while anything names it. */
    bool released;
    uint32_t exit_code;
    /* The exception that ended it, for the kernel's own report: a program reads exit_code. */
    uint32_t exception_code;
    bool running;
    bool failed;
    bool faulted;
    bool detaching;

    ProcessHandles handles;
    ProcessEnv env;

    uint32_t image_base;

    /* The region map and the directory the program runs under (ADR-054). */
    AddressSpace space;
    bool has_space;

    /* The process heap, once the process has one: none has no segment (ADR-099). */
    Heap heap;

    /* HeapCreate's heaps; a slot with no segment is free. */
    Heap private_heaps[PROCESS_PRIVATE_HEAPS];

    /* What SetErrorMode and SetUnhandledExceptionFilter were last given. */
    uint32_t error_mode;
    uint32_t exception_filter;

    /* How many entries of USER_SECTIONS have memory: whole pages of them. */
    uint32_t section_entries;

    /* The Windows a 16-bit program was made for; 0 where the executable's own header says it. */
    uint32_t made_for;

    /* What SetPriorityClass last gave it: kept, not scheduled (ADR-207). */
    uint32_t priority_class;

    /* Its current directory, a full path; empty for PROCESS_FIRST_DIRECTORY (ADR-179). */
    char current_directory[FILE_PATH_MAX];

    /* The directory it started in, likewise (file_path_full_from). */
    char start_directory[FILE_PATH_MAX];

    /* The console it is attached to, if any (ADR-170), and whether as its viewer (ADR-171). */
    Console *console;
    bool console_viewer;

    /* SetConsoleCtrlHandler's handlers, oldest first, and whether Ctrl+C is ignored. */
    uint32_t ctrl_handlers[PROCESS_CTRL_HANDLERS];
    uint32_t ctrl_handler_count;
    bool ctrl_c_ignored;

    /* Global and Local memory, made on first use (ADR-100). */
    GlobalMemory global;

    ModuleRegistry modules;

    TlsSlots tls;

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

    /* The native component it is, for one that is no Win32 program (ADR-176). */
    struct Component *component;
    /* The ports a component was given, as the TSS's map takes them, or NULL (ADR-193, ADR-571). */
    const struct TssPorts *io_ports;
    /* The files it was loaded from, held while it runs (ADR-200). */
    struct FileObject *files[PROCESS_FILES_KEPT];
    /* Its own descriptor table, which only a VM host asks for (ADR-267). */
    LdtTable ldt;
#ifdef CONFIG_GUI
    ProcessShell shell;
    uint32_t input_looks;
#endif
    /* The DOS or 16-bit program it hosts, in its own arena (ADR-269). */
    VmHostProgram hosted;
#ifdef CONFIG_VM86
    /* Its own low megabyte, for real-mode code (ADR-271). */
    Vm86Low low_megabyte;
#endif
};

/*
 * Every process there can be, at the slot the pool gives it, NULL for a free
 * one. An object takes frames of its own with its slot and gives them back
 * with it (ADR-695), so nothing may look at a process that nothing names.
 */
static ProcessPool process_pool;
static Win32Process *processes[PROCESS_POOL_SIZE];

#define PROCESS_OBJECT_SIZE                                                                        \
    (((uint32_t) sizeof(Win32Process) + PHYS_FRAME_SIZE - 1U) & ~(PHYS_FRAME_SIZE - 1U))

/* A slot of the pool and a zeroed object in it. */
static process_create_error_t take_object(PhysAllocator *allocator, Win32Process **process_out)
{
    uint32_t slot;
    PhysRange frames;

    if (!process_pool_alloc(&process_pool, &slot)) {
        return ProcessCreatePoolFull;
    }
    if (phys_allocate_aligned_range(allocator, PROCESS_OBJECT_SIZE, PHYS_FRAME_SIZE, &frames) !=
        PhysOk) {
        process_pool_free(&process_pool, slot);
        return ProcessCreateNoMemory;
    }

    Win32Process *process = phys_to_virt(frames.base);

    memset(process, 0, sizeof(*process));
    process->slot = slot;
    process->allocator = allocator;
    processes[slot] = process;
    *process_out = process;

    return ProcessCreateOk;
}

static void give_object(Win32Process *process)
{
    PhysRange frames = {virt_to_phys_kernel_direct(process), PROCESS_OBJECT_SIZE};
    PhysAllocator *allocator = process->allocator;

    processes[process->slot] = NULL;
    process_pool_free(&process_pool, process->slot);
    phys_release_range(allocator, frames);
}

/* Processes programs started that have ended and not yet been released. */
static uint32_t collect_pending;

/*
 * The process whose startup lists are being written. The module registry's
 * attach and detach walks call back with the module alone, so this is how
 * the callbacks know which process they write for.
 */
static Win32Process *recording;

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
 * The arguments go below the program's stack pointer as a __stdcall caller
 * would push them, with the startup code's callback return as the return
 * address (ADR-058).
 */
/* Where a call's payload goes: just below the program's stack, word aligned. */
static uint32_t payload_top(const TrapFrame *caller, uint32_t payload_size)
{
    return (caller->user_esp - payload_size) & ~(uint32_t) (sizeof(uint32_t) - 1);
}

uint32_t process_call_user_payload_address(uint32_t payload_size)
{
    const TrapFrame *caller = syscall_frame();

    if (caller == NULL) {
        panic("a call into the program was due outside the syscall gate");
    }

    return payload_top(caller, payload_size);
}

bool process_call_user_with(uint32_t eip, const uint32_t *arguments, size_t count,
                            const void *payload, uint32_t payload_size, size_t payload_argument,
                            uint32_t *payload_address_out, uint32_t *result_out)
{
    TrapFrame *caller = syscall_frame();

    if (caller == NULL) {
        panic("a call into the program was due outside the syscall gate");
    }

    if (count > PROCESS_CALL_USER_ARGUMENTS || payload_size > PROCESS_CALL_USER_PAYLOAD_MAX ||
        (payload != NULL && payload_argument >= count)) {
        panic("a call into the program was given too much to pass");
    }

    uint32_t words[1 + PROCESS_CALL_USER_ARGUMENTS];
    uint32_t size = (uint32_t) ((1 + count) * sizeof(words[0]));
    uint32_t top = caller->user_esp;

    memcpy(&words[1], arguments, count * sizeof(words[0]));

    if (payload != NULL) {
        top = payload_top(caller, payload_size);

        if (!user_copy_to(process_space(), top, payload, payload_size)) {
            process_abort("syscall stack");
        }

        words[1 + payload_argument] = top;

        if (payload_address_out != NULL) {
            *payload_address_out = top;
        }
    }

    uint32_t user_esp = top - size;

    words[0] = k32_image_user_code_address(USER_STARTUP_CALLBACK_RETURN);

    if (!user_copy_to(process_space(), user_esp, words, size)) {
        process_abort("syscall stack");
    }

    return thread_call_user(eip, user_esp, result_out);
}

bool process_call_user(uint32_t eip, const uint32_t *arguments, size_t count, uint32_t *result_out)
{
    return process_call_user_with(eip, arguments, count, NULL, 0, 0, NULL, result_out);
}

/*
 * LoadLibraryA and FreeLibrary run a DllMain in the middle of serving the
 * program, so the call goes out from the gate into ring 3 and comes back
 * through it (ADR-058). lpvReserved is NULL, which is how a DllMain tells
 * these apart from the attach and detach the startup code sends (ADR-044).
 */
static bool call_entry_for_library(const Module *module, uint32_t reason)
{
    uint32_t arguments[] = {module->image.base, reason, 0};
    uint32_t result;

    if (!process_call_user(module->image.base + module->headers.address_of_entry_point, arguments,
                           sizeof(arguments) / sizeof(arguments[0]), &result)) {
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

    /* A start's DLLs with an entry point fill one page's lists at most (PROVISIONAL). */
    if (recording->attach_len == USER_STARTUP_LIST_LEN) {
        return false;
    }
    recording->attach_slots[recording->attach_len] = module->slot;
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
    bool recorded = modules_attach(&process->modules, record_attach);
    recording = NULL;

    if (!recorded) {
        panic("recording a DLL attach cannot be refused");
    }

    put_startup_word(process, USER_STARTUP_EXE_ENTRY, entry);
    put_startup_word(process, USER_STARTUP_EXIT_PROCESS, exit_process_thunk());
    put_startup_word(process, USER_STARTUP_ATTACH_COUNT, process->attach_len);
    put_startup_word(process, USER_STARTUP_DETACH_COUNT, 0);
    put_startup_word(process, USER_STARTUP_CTRL_COUNT, process->ctrl_handler_count);
    put_startup_word(process, USER_STARTUP_TOP_FILTER, process->exception_filter);
}

pe_error_t process_load_library(const char *name, bool fresh, uint32_t *handle_out)
{
    return modules_load_library(&current()->modules, name, fresh, call_entry_for_library,
                                handle_out);
}

pe_error_t process_load_data(const char *name, uint32_t *handle_out)
{
    return modules_load_data(&current()->modules, name, handle_out);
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
        modules_at(&current()->modules, current()->attach_slots[i])->attached = false;
    }

    const Module *refused = modules_at(&current()->modules, current()->attach_slots[index]);

    memcpy(reason, "DllMain ", sizeof("DllMain ") - 1);
    memcpy(&reason[sizeof("DllMain ") - 1], refused->name, sizeof(refused->name));

    /* Windows 95 does not start a process one of whose DLLs refused to. */
    process_abort(reason);
}

process_create_error_t process_create(PhysAllocator *allocator, const char *image_name,
                                      const char *arguments, const char *command_line,
                                      Win32Process **process_out)
{
    Win32Process *process;
    process_create_error_t error = take_object(allocator, &process);

    if (error != ProcessCreateOk) {
        return error;
    }
    process->priority_class = NORMAL_PRIORITY_CLASS;

    if (!process_env_set_image(&process->env, image_name, arguments) ||
        (command_line != NULL && !process_env_set_command_line(&process->env, command_line))) {
        give_object(process);
        return ProcessCreateBadName;
    }

    if (!handle_table_init(&process->handles)) {
        panic("the standard handles do not fit in the handle table");
    }

    if (!address_space_create(&process->space, allocator, paging_kernel_space())) {
        give_object(process);
        return ProcessCreateNoMemory;
    }

    process->has_space = true;
    execution_context_load_space(process);

    if (!process_env_place(&process->env, &process->space)) {
        process_reap(process);
        return ProcessCreateNoMemory;
    }

    *process_out = process;

    return ProcessCreateOk;
}

process_create_error_t process_create_component(PhysAllocator *allocator, const char *name,
                                                Win32Process **process_out)
{
    Win32Process *process;
    process_create_error_t error = take_object(allocator, &process);

    if (error != ProcessCreateOk) {
        return error;
    }

    if (!process_env_set_image(&process->env, name, "")) {
        give_object(process);
        return ProcessCreateBadName;
    }

    /* Its standard handles are never reached, but a process always has a table. */
    if (!handle_table_init(&process->handles)) {
        panic("the standard handles do not fit in the handle table");
    }

    if (!address_space_create(&process->space, allocator, paging_kernel_space())) {
        give_object(process);
        return ProcessCreateNoMemory;
    }

    process->has_space = true;
    execution_context_load_space(process);
    *process_out = process;

    return ProcessCreateOk;
}

struct Component *process_component(const Win32Process *process)
{
    return process->component;
}

void process_set_component(Win32Process *process, struct Component *component)
{
    process->component = component;
}

const struct TssPorts *process_io_ports(const Win32Process *process)
{
    return process->io_ports;
}

void process_set_io_ports(Win32Process *process, const struct TssPorts *ports)
{
    process->io_ports = ports;
}

/* Whether any thread slot, a zombie's included, still belongs to the process. */
static bool has_threads(const Win32Process *process)
{
    return thread_any_of(process);
}

/*
 * The object goes back, and its slot, once the process is released and
 * nothing names it: no handle in any table, no wait, and no thread kept for a
 * handle of its own.
 */
static void give_object_if_unnamed(Win32Process *process)
{
    if (process->released && process->references == 0 && !has_threads(process)) {
        give_object(process);
    }
}

/*
 * Everything of the process but its slot. What its table named goes first,
 * so its own threads no longer counted by it can go with the rest, and a
 * thread another table still names stays behind, ended, without its stacks.
 * A directory must not be freed while CR3 still points at it.
 */
static size_t release(Win32Process *process)
{
    size_t left_mapped = 0;

#ifdef CONFIG_GUI
    user32_release_process(process_id(process));
#endif

    if (process->has_space) {
        /* Events and mappings are the machine's; a handle or a view held a reference. */
        handle_table_release_objects(&process->handles);
        /* Its files are closed now, so a volume it had locked can be mounted again (ADR-602). */
        volume_drop_locks(process_id(process));
        thread_destroy_process(process, &process->space);
        if (execution_context_loaded() == process) {
            execution_context_load_space(NULL);
        }
        process->has_space = false;

        shared_views_release_process(shared_views_machine(), shared_objects_machine(),
                                     process_id(process));
        atoms_release_owner(atoms_machine(), process_id(process));

#ifdef CONFIG_VM86
        vm86_low_release(&process->space.vm, &process->low_megabyte);
#endif
        modules_destroy(&process->modules);
        left_mapped = address_space_destroy(&process->space);
    }

    process_leave_console(process);
    component_process_released(process);
    ldt_table_release(&process->ldt);
    process->released = true;
    execution_context_forget(process);

    return left_mapped;
}

size_t process_reap(Win32Process *process)
{
    /* The controller reads a process after it ends; it is never left there for collection. */
    if (process->program_made && !process->released && !process->running) {
        collect_pending--;
    }

    size_t left_mapped = release(process);

    execution_context_load_space(NULL);
    give_object_if_unnamed(process);

    return left_mapped;
}

LdtTable *process_ldt(Win32Process *process)
{
    return &process->ldt;
}

#ifdef CONFIG_GUI
ProcessShell *process_shell(Win32Process *process)
{
    return &process->shell;
}

uint32_t *process_input_looks(Win32Process *process)
{
    return &process->input_looks;
}
#endif

VmHostProgram *process_vm_host_program(Win32Process *process)
{
    return &process->hosted;
}

#ifdef CONFIG_VM86
Vm86Low *process_vm86_low(Win32Process *process)
{
    return &process->low_megabyte;
}
#endif

VmSpace *process_vm_space(Win32Process *process)
{
    return process->has_space ? &process->space.vm : NULL;
}

static void set_state(Win32Process *process, process_slot_state_t state)
{
    process_pool.slots[process->slot].state = state;
}

uint32_t process_id(const Win32Process *process)
{
    return process_pool.slots[process->slot].pid;
}

size_t process_count(void)
{
    return process_pool_count(&process_pool);
}

size_t process_running_count(void)
{
    size_t count = 0;

    for (size_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        if (processes[i] != NULL && processes[i]->running) {
            count++;
        }
    }

    return count;
}

size_t process_list_programs(ProcessFacts *facts, size_t capacity)
{
    size_t count = 0;

    for (size_t i = 0; i < PROCESS_POOL_SIZE && count < capacity; i++) {
        Win32Process *process = processes[i];

        if (process == NULL || !process->running || process->component != NULL) {
            continue;
        }

        ProcessFacts *fact = &facts[count++];
        const char *path = process_env_module_path(process_env_of(process));
        size_t length = strlen(path);

        fact->pid = process_id(process);
        fact->parent_pid = process->parent_pid;
        fact->threads = thread_count_of(process);
        fact->priority_class = process->priority_class;
        fact->image_base = process->image_base;
        if (length >= sizeof(fact->path)) {
            length = sizeof(fact->path) - 1;
        }
        memcpy(fact->path, path, length);
        fact->path[length] = '\0';
    }

    return count;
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

Heap *process_heap_of(Win32Process *process)
{
    return &process->heap;
}

GlobalMemory *process_global_memory_of(Win32Process *process)
{
    return &process->global;
}

Heap *process_heap(void)
{
    Win32Process *process = process_current();

    return process == NULL || process->heap.segments_len == 0 ? NULL : &process->heap;
}

Console *process_console(void)
{
    return current()->console;
}

Console *process_console_of(const Win32Process *process)
{
    return process->console;
}

void process_join_console(Win32Process *process, Console *console)
{
    if (process->console != NULL) {
        panic("a process joined a second console");
    }
    console_attach(console);
    process->console = console;
}

_Static_assert(PROCESS_CTRL_HANDLERS == USER_STARTUP_CTRL_LEN,
               "the startup block holds every handler a process keeps");

/* The control thread reads them from the block, which the program cannot write. */
bool process_add_ctrl_handler(uint32_t handler)
{
    Win32Process *process = current();
    uint32_t index = process->ctrl_handler_count;

    if (index == PROCESS_CTRL_HANDLERS) {
        return false;
    }
    process->ctrl_handlers[index] = handler;
    process->ctrl_handler_count = index + 1U;
    put_startup_word(process, USER_STARTUP_CTRL_LIST + index * sizeof(uint32_t), handler);
    put_startup_word(process, USER_STARTUP_CTRL_COUNT, process->ctrl_handler_count);

    return true;
}

/*
 * A thread in each running process attached to the console, or only in the
 * one @p pid names, starts at the control dispatcher with the event; an
 * ignored Ctrl+C starts none, nor does a close where no handler could hear
 * it, and the console's viewer, which is no client of it, hears nothing
 * (ADR-171). Each thread is made in its own process's
 * space, so the caller's is loaded again before anything else of its own
 * is touched.
 */
bool process_ctrl_event(const Console *console, uint32_t event, uint32_t pid)
{
    Win32Process *caller = process_current();
    bool reached = false;

    for (uint32_t slot = 0; slot < PROCESS_POOL_SIZE; slot++) {
        Win32Process *process = processes[slot];
        Thread *thread;

        if (process == NULL || !process->running || process->console != console ||
            process->console_viewer || (pid != 0 && process_id(process) != pid)) {
            continue;
        }
        reached = true;
        if ((event == PROCESS_CTRL_C_EVENT && process->ctrl_c_ignored) ||
            (event == PROCESS_CTRL_CLOSE_EVENT && process->ctrl_handler_count == 0)) {
            continue;
        }
        if (process_create_thread(process, process_stack_size(process, 0),
                                  k32_image_user_code_address(USER_STARTUP_CTRL), event,
                                  &thread) == ThreadOk) {
            scheduler_add(thread);
        }
    }
    if (caller != NULL) {
        execution_context_load_space(caller);
    }

    return reached;
}

uint32_t process_ctrl_handlers_of(const Win32Process *process, uint32_t *handlers_out)
{
    memcpy(handlers_out, process->ctrl_handlers,
           process->ctrl_handler_count * sizeof(process->ctrl_handlers[0]));

    return process->ctrl_handler_count;
}

void process_set_ctrl_c_ignored(bool ignored)
{
    current()->ctrl_c_ignored = ignored;
}

bool process_ctrl_c_ignored_of(const Win32Process *process)
{
    return process->ctrl_c_ignored;
}

void process_inherit_ctrl_c(Win32Process *child, const Win32Process *parent)
{
    child->ctrl_c_ignored = parent != NULL && parent->ctrl_c_ignored;
}

void process_view_console(Win32Process *view, Console *console)
{
    if (view->console != NULL) {
        panic("a view was attached to a second console");
    }
    console_hold(console);
    console->view_pid = process_id(view);
    view->console = console;
    view->console_viewer = true;
}

/*
 * A view the kernel started ends once its console and the console's owner
 * have both gone, as a console's window does; it is no program's to end.
 * The view never ends a console's program itself, so it is never the
 * process running here. A view with a window is told, and closes the window
 * and ends by itself: a window its own thread destroys hands the foreground
 * to the window active before it, as Windows 95's does when a DOS box is
 * closed, where a process ended holding the active window leaves none
 * active (ADR-322). One that has made no window yet is ended here.
 */
static void end_view(uint32_t pid)
{
    Win32Process *view = process_find_running(pid);

    if (view == NULL) {
        return;
    }
    if (view == process_current()) {
        panic("a console's view was ended from inside its own call");
    }
    if (!console_view_told_end(pid)) {
        process_terminate(view, 0);
    }
}

uint32_t process_console_origin(const Win32Process *process)
{
    const Console *console = process->console;

    if (console == NULL || process->console_viewer) {
        return CONSOLE_ORIGIN_NONE;
    }

    uint32_t origin =
        console->owner_pid == process_id(process) ? CONSOLE_ORIGIN_OWN : CONSOLE_ORIGIN_PARENT;

    return console->view_pid != 0 ? origin | CONSOLE_ORIGIN_WINDOW : origin;
}

void process_leave_console(Win32Process *process)
{
    Console *console = process->console;

    if (console == NULL) {
        return;
    }
    process->console = NULL;
    if (process->console_viewer) {
        process->console_viewer = false;
        if (console->view_pid == process_id(process)) {
            console->view_pid = 0;
        }
        console_release(console);
        return;
    }

    uint32_t view = console_detach(console);

    if (view != 0) {
        end_view(view);
    }
}

uint32_t process_swap_error_mode(uint32_t mode)
{
    Win32Process *process = current();
    uint32_t previous = process->error_mode;

    process->error_mode = mode;

    return previous;
}

uint32_t process_error_mode(void)
{
    return current()->error_mode;
}

void process_set_error_mode_of(Win32Process *process, uint32_t mode)
{
    process->error_mode = mode;
}

const char *process_current_directory_of(const Win32Process *process)
{
    return process->current_directory[0] != '\0' ? process->current_directory
                                                 : PROCESS_FIRST_DIRECTORY;
}

const char *process_current_directory(void)
{
    return process_current_directory_of(current());
}

void process_set_current_directory_of(Win32Process *process, const char *path)
{
    size_t length = strlen(path);

    if (length >= sizeof(process->current_directory)) {
        panic("a current directory longer than a path");
    }
    memcpy(process->current_directory, path, length + 1);
}

void process_start_in_directory(Win32Process *process, const char *path)
{
    process_start_in_directories(process, path, path);
}

void process_start_in_directories(Win32Process *process, const char *current, const char *started)
{
    process_set_current_directory_of(process, started);
    memcpy(process->start_directory, process->current_directory, sizeof(process->start_directory));
    process_set_current_directory_of(process, current);
}

file_path_error_t process_path_full_sized(const char *name, char *out, uint32_t size,
                                          int32_t *part_out)
{
    const Win32Process *process = current();
    const char *started =
        process->start_directory[0] != '\0' ? process->start_directory : PROCESS_FIRST_DIRECTORY;

    return file_path_full_from(process_current_directory_of(process), started, name, out, size,
                               part_out);
}

file_path_error_t process_path_full(const char *name, char *out, int32_t *part_out)
{
    return process_path_full_sized(name, out, FILE_PATH_MAX, part_out);
}

bool process_any_current_directory(const char *path)
{
    for (size_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        const Win32Process *process = processes[i];

        if (process != NULL && process->running && process->component == NULL &&
            libk_strcasecmp(process_current_directory_of(process), path) == 0) {
            return true;
        }
    }

    return false;
}

#define SECTION_ENTRIES_IN_A_PAGE (VM_PAGE_SIZE >> USER_SECTION_SIZE_SHIFT)

_Static_assert(USER_SECTIONS + (USER_SECTIONS_MOST << USER_SECTION_SIZE_SHIFT) ==
                   PROCESS_PARAMETERS_BASE + PROCESS_PARAMETERS_SIZE,
               "the table of sections is the parameters reservation's end");

/* The pages before the one that is asked for come along, so that the table has no holes. */
bool process_reach_section(uint32_t index)
{
    Win32Process *process = current();
    uint32_t had = process->section_entries;
    uint32_t nobodys = USER_SECTION_NOBODYS;

    if (index < had) {
        return true;
    }
    if (index >= USER_SECTIONS_MOST) {
        return false;
    }

    uint32_t entries = (index / SECTION_ENTRIES_IN_A_PAGE + 1U) * SECTION_ENTRIES_IN_A_PAGE;

    if (address_space_commit(&process->space, USER_SECTIONS + (had << USER_SECTION_SIZE_SHIFT),
                             (entries - had) << USER_SECTION_SIZE_SHIFT, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk ||
        !process_copy_out((void *) (uintptr_t) (USER_SECTIONS + USER_SECTION_NAME), &nobodys,
                          sizeof(nobodys))) {
        return false;
    }
    process->section_entries = entries;
    put_startup_word(process, USER_STARTUP_SECTION_COUNT, entries);

    return true;
}

/* Kept where the program's own dispatch reads it too (ADR-247). */
uint32_t process_swap_exception_filter(uint32_t filter)
{
    Win32Process *process = current();
    uint32_t previous = process->exception_filter;

    process->exception_filter = filter;
    put_startup_word(process, USER_STARTUP_TOP_FILTER, filter);

    return previous;
}

Heap *process_private_heap_of(Win32Process *process, uint32_t index)
{
    return &process->private_heaps[index];
}

LoadedImage *process_loaded_image(void)
{
    return &current()->image;
}

static uint32_t subsystem_version(const PeHeaders *headers)
{
    return ((uint32_t) headers->major_subsystem_version << 16) | headers->minor_subsystem_version;
}

uint32_t process_made_for(Win32Process *process)
{
    return process->made_for != 0 ? process->made_for
                                  : subsystem_version(&process_loaded_image_of(process)->headers);
}

void process_set_made_for(Win32Process *process, uint32_t version)
{
    process->made_for = version;
}

uint32_t process_instance_made_for(Win32Process *process, uint32_t instance)
{
    const Module *module = modules_find_handle(process_modules_of(process), instance);

    if (module != NULL) {
        return subsystem_version(&module->headers);
    }

    return system_dll_at(instance) != NULL ? WINDOWS_4_0 : process_made_for(process);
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

bool process_user_string_readable(const char *pointer, uint32_t max)
{
    const VmSpace *space = process_space();

    return space != NULL && user_string_readable(space, (uint32_t) (uintptr_t) pointer, max);
}

bool process_user_string_length(const char *pointer, uint32_t most, uint32_t *length_out)
{
    const VmSpace *space = process_space();

    return space != NULL &&
           user_string_length(space, (uint32_t) (uintptr_t) pointer, most, length_out);
}

bool process_copy_in(void *dest, const void *pointer, uint32_t size)
{
    const VmSpace *space = process_space();

    return space != NULL && user_copy_from(space, dest, (uint32_t) (uintptr_t) pointer, size);
}

bool process_copy_out(void *pointer, const void *src, uint32_t size)
{
    const VmSpace *space = process_space();

    return space != NULL && user_copy_to(space, (uint32_t) (uintptr_t) pointer, src, size);
}

user_access_result_t process_user_string(char *dest, size_t dest_size, const char *pointer)
{
    const VmSpace *space = process_space();

    if (space == NULL) {
        return UserAccessFault;
    }

    return user_copy_string(space, dest, dest_size, (uint32_t) (uintptr_t) pointer);
}

user_access_result_t process_user_wide_string(char *dest, size_t dest_size, const uint16_t *pointer)
{
    for (size_t i = 0; i < dest_size; i++) {
        uint16_t unit;
        uint8_t byte = '?';

        if (!process_copy_in(&unit, pointer + i, sizeof(unit))) {
            return UserAccessFault;
        }
        if (unit == 0) {
            dest[i] = '\0';
            return UserAccessOk;
        }
        (void) codepage_from_unicode(CODEPAGE_ANSI, unit, &byte);
        dest[i] = (char) byte;
    }
    dest[dest_size - 1] = '\0';

    return UserAccessTooLong;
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

uint32_t process_image_base(void)
{
    return current()->image_base;
}

ProcessHandles *process_handles(void)
{
    return &current()->handles;
}

ProcessHandles *process_handles_of(Win32Process *process)
{
    return &process->handles;
}

TlsSlots *process_tls(void)
{
    return &current()->tls;
}

ProcessEnv *process_env_of(Win32Process *process)
{
    return &process->env;
}

const ProcessEnv *process_env(void)
{
    return &current()->env;
}

static void flush_output(void)
{
    handle_table_flush_output(&current()->handles);
}

/*
 * Every thread reserves what the program's header asks for, and one created
 * with a larger size takes that instead (Q125STK). A header that asks for less
 * than the least gets the least.
 */
uint32_t process_stack_size(const Win32Process *process, uint32_t asked)
{
    uint32_t size = process->image.headers.size_of_stack_reserve;

    if (asked > size) {
        size = asked;
    }
    if (size < THREAD_STACK_SIZE) {
        return THREAD_STACK_SIZE;
    }
    if (size > THREAD_STACK_SIZE_MAX) {
        return THREAD_STACK_SIZE_MAX;
    }

    return (size + REGIONS_GRANULARITY - 1U) & ~(REGIONS_GRANULARITY - 1U);
}

/* Which process has a space: the current one but for a copy into another's. */
static Win32Process *process_of_space(const VmSpace *space)
{
    Win32Process *loaded = execution_context_loaded();

    if (loaded != NULL && &loaded->space.vm == space) {
        return loaded;
    }
    for (uint32_t slot = 0; slot < PROCESS_POOL_SIZE; slot++) {
        if (processes[slot] != NULL && &processes[slot]->space.vm == space) {
            return processes[slot];
        }
    }

    return NULL;
}

bool process_give_page(const VmSpace *space, uint32_t page)
{
    Win32Process *process = process_of_space(space);

    return process != NULL && thread_stack_reach(thread_of_stack(process, page), &process->space,
                                                 page) != ThreadStackElsewhere;
}

static thread_error_t create_primary(Win32Process *process, bool make_current)
{
    thread_error_t error =
        thread_create(process, &process->space, process_stack_size(process, 0), &process->primary);

    if (error == ThreadOk) {
        if (make_current) {
            thread_make_current(process->primary);
        }
        set_state(process, ProcessSlotReady);
    }

    return error;
}

thread_error_t process_create_primary_thread(Win32Process *process)
{
    return create_primary(process, true);
}

/*
 * A program's child gets its thread while the program's own thread is the
 * one running, inside its call: the child's waits for the scheduler.
 */
thread_error_t process_create_child_thread(Win32Process *process)
{
    return create_primary(process, false);
}

thread_error_t process_create_component_thread(Win32Process *process, uint32_t stack_size)
{
    thread_error_t error = thread_create(process, &process->space, stack_size, &process->primary);

    if (error == ThreadOk && !thread_stack_fill(&process->space, process->primary)) {
        thread_destroy(&process->space, process->primary);
        process->primary = NULL;
        error = ThreadNoMemory;
    }
    if (error == ThreadOk) {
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
/* Its files go back before its waiters wake, which may delete them at once. */
static void give_files_back(Win32Process *process)
{
    for (uint32_t i = 0; i < PROCESS_FILES_KEPT; i++) {
        if (process->files[i] != NULL) {
            file_object_release(process->files[i]);
            process->files[i] = NULL;
        }
    }
    for (size_t slot = 0; slot < modules_slots(&process->modules); slot++) {
        process_drop_module_file(process, slot);
    }
}

static void put_path(char *row, const char *path)
{
    size_t length = path != NULL ? strlen(path) : 0;

    if (length >= MODULES_PATH_SIZE) {
        length = 0;
    }
    memcpy(row, path != NULL ? path : "", length);
    row[length] = '\0';
}

void process_set_module_path(Win32Process *process, size_t slot, const char *path,
                             const char *short_path)
{
    Module *module = modules_at(&process->modules, slot);

    put_path(module->path, path);
    put_path(module->short_path, path != NULL ? short_path : NULL);
}

const char *process_module_path(const Win32Process *process, size_t slot)
{
    return slot < modules_slots(&process->modules) ? modules_at(&process->modules, slot)->path : "";
}

const char *process_module_short_path(const Win32Process *process, size_t slot)
{
    return slot < modules_slots(&process->modules) ? modules_at(&process->modules, slot)->short_path
                                                   : "";
}

void process_keep_module_file(Win32Process *process, size_t slot, struct FileObject *file)
{
    process_drop_module_file(process, slot);
    modules_at(&process->modules, slot)->held = file;
}

void process_drop_module_file(Win32Process *process, size_t slot)
{
    Module *module = modules_at(&process->modules, slot);

    if (module->held != NULL) {
        file_object_release(module->held);
        module->held = NULL;
    }
}

bool process_keep_file(Win32Process *process, struct FileObject *file)
{
    for (uint32_t i = 0; i < PROCESS_FILES_KEPT; i++) {
        if (process->files[i] == NULL) {
            process->files[i] = file;
            return true;
        }
    }

    return false;
}

static void end(Win32Process *process)
{
    Thread *ending = thread_current();

    thread_stop_others(process, ending);

    /*
     * The thread that ends the process ends with it. Unless it returned a code
     * of its own, it reads as the others do (PROVISIONAL: Q54PROC showed only
     * that its code is not the process's).
     */
    if (ending != NULL && ending->process == process) {
        thread_end_with(ending, ending->returned ? ending->exit_code : PROCESS_ABNORMAL_EXIT_CODE);
    }
#ifdef CONFIG_GUI
    /*
     * Its windows leave the screen as it ends, not when the controller reaps
     * it, so what they covered is repainted while the process only waits to
     * be reaped (Q09EXPOS, child_runs).
     */
    user32_release_process(process_id(process));
#endif
    process->running = false;
    set_state(process, ProcessSlotExited);
    give_files_back(process);
    /* And its connections end with it, not when its handles go, which nobody waits for. */
    (void) handle_table_close_sockets(&process->handles);
    component_process_ended(process);
    wave_process_ended(process);
    fm_process_ended(process);
    system_sounds_process_ended(process);
    process_leave_console(process);
    console_owner_gone(process_id(process), end_view);

    Thread *waiter;

    while ((waiter = wait_queue_pop(&process->ended)) != NULL) {
        scheduler_wake(waiter, 0);
    }

    if (process->program_made) {
        collect_pending++;
    }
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

/*
 * Until the thread ends or parks; the process is current while it runs. The
 * controller reads the process once the run is over, so its space is loaded
 * again then, whichever thread ran last: a child it started may have.
 */
static process_outcome_t run_until_stopped(Win32Process *process, Thread *thread)
{
    execution_context_load_space(process);
    set_state(process, ProcessSlotRunning);

    thread_run(thread);

    execution_context_load_space(process);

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
    process->exception_code = 0;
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

void process_queue_component(Win32Process *process, uint32_t entry)
{
    Thread *thread = process->primary;

    if (thread == NULL || thread->state != ThreadNew) {
        panic("a component was started without a new thread");
    }

    execution_context_load_space(process);

    process->exit_code = 0;
    process->running = true;
    thread_set_entry(thread, entry, thread->stack_base + thread->stack_size);
    set_state(process, ProcessSlotRunning);
    scheduler_add(thread);
}

/*
 * A child made with CREATE_SUSPENDED: it is running as far as anyone asking
 * can tell (Q54PROC held: 258, STILL_ACTIVE), but its thread waits for a
 * ResumeThread before the scheduler sees it.
 */
void process_queue_held(Win32Process *process)
{
    Thread *thread = prepare_start(process);

    set_state(process, ProcessSlotRunning);
    thread->suspend_count = 1;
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

uint32_t process_priority_class(const Win32Process *process)
{
    return process->priority_class;
}

void process_set_priority_class(Win32Process *process, uint32_t priority_class)
{
    process->priority_class = priority_class;
}

uint32_t process_exception_code(void)
{
    return current()->exception_code;
}

void process_hold(Win32Process *process)
{
    process->references++;
}

void process_drop(Win32Process *process)
{
    if (process->references == 0) {
        panic("a process handle was closed that held no reference");
    }
    process->references--;
    give_object_if_unnamed(process);
}

void process_thread_gone(Win32Process *process)
{
    give_object_if_unnamed(process);
}

Win32Process *process_find_running(uint32_t pid)
{
    uint32_t slot;

    if (!process_pool_find(&process_pool, pid, &slot) || !processes[slot]->running) {
        return NULL;
    }

    return processes[slot];
}

void process_set_program_made(Win32Process *process)
{
    process->program_made = true;
}

void process_set_parent(Win32Process *process, const Win32Process *parent)
{
    process->parent_pid = process_id(parent);
}

/*
 * A process a program started is released by the kernel itself once it has
 * ended, at the first point after that when none of its threads is on the
 * CPU: on the way back to ring 3 of whichever thread runs next, or in the
 * controller once nothing runs. Never inside end(), whose caller is still
 * on its own thread's stack. Whatever space was loaded before is loaded
 * again, so the thread about to run returns into its own.
 */
void process_collect(void)
{
    if (collect_pending == 0) {
        return;
    }

    const Thread *running = thread_current();
    bool on_cpu = running != NULL && running->state == ThreadRunning;
    Win32Process *loaded = execution_context_loaded();

    for (size_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        Win32Process *process = processes[i];

        if (process_pool.slots[i].state != ProcessSlotExited || !process->program_made ||
            process->released || (on_cpu && running->process == process)) {
            continue;
        }

        if (loaded == process) {
            loaded = NULL;
        }
        release(process);
        collect_pending--;
        give_object_if_unnamed(process);
    }

    execution_context_load_space(on_cpu ? running->process : loaded);
}

/*
 * Another process, or the controller, ends a process none of whose threads
 * is running: they stop where they are, each ending with 0xFFFFFFFF, and
 * none of its DLLs hears of it, as TerminateProcess has it. What it wrote
 * and had not yet finished a line of is written out.
 */
void process_terminate(Win32Process *process, uint32_t code)
{
    if (!process->running) {
        return;
    }

    process->exit_code = code;
    handle_table_flush_output(&process->handles);
    thread_stop_others(process, NULL);
    end(process);
}

void process_terminate_others(const Win32Process *keep)
{
    for (size_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        Win32Process *process = processes[i];

        if (process != NULL && process != keep && process->running) {
            process_terminate(process, PROCESS_ABNORMAL_EXIT_CODE);
        }
    }
}

/* What a process ended with its session leaves as its exit code (PROVISIONAL: never seen). */
#define SESSION_END_EXIT_CODE 0U

void process_end_session(const Win32Process *init, const Win32Process *caller)
{
    for (size_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        Win32Process *process = processes[i];

        if (process == NULL || !process->running || process == init || process == caller ||
            process->component != NULL) {
            continue;
        }

        bool init_viewer = init != NULL && init->console != NULL && process->console_viewer &&
                           process->console == init->console;

        if (!init_viewer) {
            process_terminate(process, SESSION_END_EXIT_CODE);
        }
    }
}

void process_end_others(const Win32Process *keep)
{
    process_terminate_others(keep);
    process_collect();
}

void process_end_others_but_components(const Win32Process *keep)
{
    for (size_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        Win32Process *process = processes[i];

        if (process != NULL && process != keep && process->component == NULL && process->running) {
            process_terminate(process, PROCESS_ABNORMAL_EXIT_CODE);
        }
    }
    process_collect();
}

/*
 * The kernel lock given up as a thread gives it up anywhere, what was left
 * for now done first, with interrupts on like any of the kernel's work.
 * Entered and left with them off.
 */
static void give_up_kernel(void)
{
    cpu_enable_interrupts();
    process_collect();
    scheduler_serve_pending();
    cpu_disable_interrupts();
    scheduler_lock_leave();
}

/*
 * The kernel lock is given up on the way (ADR-350); a thread back from an
 * interrupt takes it, if nobody holds it, to do the work left for such a
 * point. Whether the frame can be returned with is decided without the lock,
 * interrupts off; a fault that finds is the lock's work, and the frame it
 * leaves is decided on again. A virtual-8086 run is ended or kept on under
 * the lock too, after the preemption point as before; a protected-mode one,
 * whose frame needs that decision, before it (ADR-334).
 */
void process_return_to_user(TrapFrame *frame)
{
    for (;;) {
        if (scheduler_lock_owned() || scheduler_lock_try()) {
            give_up_kernel();
        }
        scheduler_preempt(frame);

        /*
         * Read with interrupts off, as they stay until the frame is returned
         * with: a SuspendThread that runs before then is seen here.
         */
        if (thread_current()->suspend_count != 0) {
            scheduler_lock_enter();
            cpu_enable_interrupts();
            thread_wait_while_suspended();
            cpu_disable_interrupts();
            continue;
        }

#ifdef CONFIG_VM86
        if (vm86_protected_due()) {
            scheduler_lock_enter();
            cpu_enable_interrupts();
            vm86_protected_stop(frame);
        }
#endif

        UserFrameFault fault;

        if (user_frame_returnable(frame, &fault)) {
            break;
        }
        scheduler_lock_enter();
        cpu_enable_interrupts();
        user_frame_refuse(frame, &fault);
        cpu_disable_interrupts();
    }

#ifdef CONFIG_VM86
    if (trap_frame_from_v86(frame)) {
        scheduler_lock_enter();
        cpu_enable_interrupts();
        vm86_return(frame);
        cpu_disable_interrupts();
        give_up_kernel();
        scheduler_preempt(frame);
    }
#endif
}

uint32_t process_references(const Win32Process *process)
{
    return process->references;
}

bool process_running(const Win32Process *process)
{
    return process->running;
}

WaitQueue *process_ended_queue(Win32Process *process)
{
    return &process->ended;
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

void process_exit_with_session(void)
{
    current()->exit_code = SESSION_END_EXIT_CODE;
    process_detached();
}

void process_end_thread(uint32_t code)
{
    if (!thread_others_live(current(), thread_current())) {
        /* Its code is its own, even as it ends the process (PROVISIONAL, unmeasured). */
        thread_current()->exit_code = code;
        thread_current()->returned = true;
        process_exit(code);
        return;
    }

#ifdef CONFIG_GUI
    /* Its windows and its message queue go with it, the process going on (ADR-226). */
    user32_release_thread(thread_current()->tid);
#endif
    thread_return(code);
}

/*
 * The last of a thread's process ends the process, which hears no more of it
 * than the thread's own DLLs do (PROVISIONAL: Q113THR ended none so).
 */
__attribute__((noreturn)) static void end_condemned(void)
{
    Thread *thread = thread_current();

    if (!thread_others_live(current(), thread)) {
        thread->returned = true;
        current()->exit_code = thread->exit_code;
        process_detached();
    }

#ifdef CONFIG_GUI
    user32_release_thread(thread->tid);
#endif
    thread_return(thread->exit_code);
}

/* A condemned thread's turn (thread_condemn), which begins as a call into the kernel does. */
__attribute__((noreturn)) static void condemned_turn(void)
{
    scheduler_lock_enter();
    cpu_enable_interrupts();
    end_condemned();
}

void process_terminate_thread(Thread *thread, uint32_t code)
{
    if (thread->state == ThreadTerminated || thread->condemned) {
        return;
    }
    if (thread != thread_current()) {
        thread_condemn(thread, code, condemned_turn);
        return;
    }
    thread->condemned = true;
    thread->exit_code = code;
    end_condemned();
}

__attribute__((noreturn)) void process_detached(void)
{
    if (!current()->running) {
        panic("a process ended with no process running");
    }

    flush_output();

    /*
     * Its views of files are written back in its own last call, before
     * anything waiting for it wakes (ADR-201); a process the system ends
     * writes nothing back (PROVISIONAL).
     */
    kernel32_mappings_process_ended(process_id(current()));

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
    flush_output();

    serial_write("APP: fault ");
    serial_write_line(reason);

    process_stop();
}

__attribute__((noreturn)) void process_stop(void)
{
    if (!current()->running) {
        panic("an application fault was reported outside a process");
    }

    /*
     * The program did not terminate, it was stopped, so the run is not an
     * ordinary exit. Whoever asks for its code reads what a process the system
     * ended reads (PROVISIONAL: Windows 95 has no such stop to measure).
     */
    current()->exit_code = PROCESS_ABNORMAL_EXIT_CODE;
    current()->failed = true;
    end(current());

    thread_exit();
}

__attribute__((noreturn)) void process_finish(void)
{
    current()->exit_code = 0;
    end(current());

    thread_exit();
}

#define VECTOR_DIVIDE_ERROR 0x00U
#define VECTOR_INVALID_OPCODE 0x06U
#define VECTOR_GENERAL_PROTECTION 0x0DU
#define VECTOR_PAGE_FAULT 0x0EU
#define VECTOR_COPROCESSOR_ERROR 0x10U

/*
 * Exception codes as Win32 reports them. A #GP with a privileged or port
 * instruction at the faulting address is the one case told apart: it is what
 * a program trying cli, sti, hlt or in/out gets on Windows 95.
 */
#define STATUS_ACCESS_VIOLATION 0xC0000005U
#define STATUS_ILLEGAL_INSTRUCTION 0xC000001DU
#define STATUS_STACK_OVERFLOW 0xC00000FDU
#define STATUS_INTEGER_DIVIDE_BY_ZERO 0xC0000094U
#define STATUS_PRIVILEGED_INSTRUCTION 0xC0000096U

static bool is_privileged_opcode(uint8_t opcode)
{
    return opcode == 0xFA || opcode == 0xFB || opcode == 0xF4 ||
           (opcode >= 0xE4 && opcode <= 0xE7) || (opcode >= 0xEC && opcode <= 0xEF) ||
           (opcode >= 0x6C && opcode <= 0x6F);
}

/*
 * INT 3 traps through its gate on Windows 95 and raises a breakpoint after the
 * instruction. Here every gate but INT 30h is closed to ring 3, so it arrives
 * as a general protection fault naming vector 3's gate, at the instruction:
 * one byte for CC, two for CD 03. Anything else answers 0.
 */
#define BREAKPOINT_GATE_ERROR 0x1AU

/* A selector of the process's own table rather than the GDT's. */
#define SELECTOR_LOCAL 0x4U

/*
 * The instruction's byte at EIP and @p offset past it, at CS's base for code
 * of the process's own table (ADR-268); none for an entry that is gone.
 */
static bool code_byte(const TrapFrame *frame, uint32_t offset, uint8_t *byte)
{
    uint32_t base = 0;
    uint32_t selector = TRAP_FRAME_SELECTOR(frame->cs);
    LdtDescriptor descriptor;

    if ((selector & SELECTOR_LOCAL) != 0) {
        if (!ldt_table_find(&current()->ldt, selector, &descriptor) ||
            !ldt_code_loadable(descriptor, frame->eip + offset)) {
            return false;
        }
        base = ldt_descriptor_base(descriptor);
    }

    return process_space() != NULL &&
           user_copy_from(process_space(), byte, base + frame->eip + offset, sizeof(*byte));
}

static uint32_t breakpoint_length(const TrapFrame *frame)
{
    uint8_t bytes[2];

    if (frame->vector != VECTOR_GENERAL_PROTECTION || frame->error_code != BREAKPOINT_GATE_ERROR ||
        !code_byte(frame, 0, &bytes[0])) {
        return 0;
    }
    if (bytes[0] == 0xCC) {
        return 1;
    }
    if (bytes[0] == 0xCD && code_byte(frame, 1, &bytes[1]) && bytes[1] == 0x03) {
        return 2;
    }

    return 0;
}

/* A page fault's error code says that the page was there, but not open to the access. */
#define PAGE_FAULT_PRESENT 0x01U

/* A stack grows by its own thread's touch; another thread's is a fault (Q125STK). */
static thread_stack_reach_t reach_stack(const TrapFrame *frame, uint32_t cr2)
{
    if (frame->vector != VECTOR_PAGE_FAULT || (frame->error_code & PAGE_FAULT_PRESENT) != 0 ||
        !current()->running || current()->component != NULL) {
        return ThreadStackElsewhere;
    }

    return thread_stack_reach(thread_current(), &current()->space, cr2);
}

/* An error of the x87's, as Windows 95 names each (Q132X87). */
static uint32_t float_exception_code(void)
{
    switch (fpu_error()) {
    case FpuErrorZeroDivide:
        return EXCEPTION_FLT_DIVIDE_BY_ZERO;
    case FpuErrorOverflow:
        return EXCEPTION_FLT_OVERFLOW;
    case FpuErrorUnderflow:
        return EXCEPTION_FLT_UNDERFLOW;
    case FpuErrorInexact:
        return EXCEPTION_FLT_INEXACT_RESULT;
    case FpuErrorInvalid:
    case FpuErrorNone:
    default:
        return EXCEPTION_FLT_INVALID_OPERATION;
    }
}

static uint32_t exception_code(const TrapFrame *frame)
{
    uint8_t opcode;

    if (breakpoint_length(frame) != 0) {
        return EXCEPTION_BREAKPOINT;
    }

    switch (frame->vector) {
    case VECTOR_DIVIDE_ERROR:
        return STATUS_INTEGER_DIVIDE_BY_ZERO;

    case VECTOR_INVALID_OPCODE:
        return STATUS_ILLEGAL_INSTRUCTION;

    case VECTOR_GENERAL_PROTECTION:
        if (code_byte(frame, 0, &opcode) && is_privileged_opcode(opcode)) {
            return STATUS_PRIVILEGED_INSTRUCTION;
        }
        return STATUS_ACCESS_VIOLATION;

    case VECTOR_COPROCESSOR_ERROR:
        return float_exception_code();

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

static void report_fault(const TrapFrame *frame, uint32_t eip, uint32_t cr2)
{
    Thread *thread = thread_current();

    serial_write("USER_EXCEPTION: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" tid=");
    serial_write_dec(thread != NULL ? thread->tid : 0);
    serial_write(" vector=");
    write_hex2(frame->vector);
    serial_write(" eip=");
    serial_write_hex8(eip);
    serial_write(" error=");
    serial_write_hex8(frame->error_code);
    serial_write(" cr2=");
    serial_write_hex8(cr2);
    serial_putc('\n');

    if (frame->vector == VECTOR_PAGE_FAULT) {
        idt_report_page_fault(frame, cr2);
    }
}

/*
 * A fault from flat code has its line whether a frame takes it or not; one
 * from a VM host's 16-bit code is the host's to serve, INT 21h among them, and
 * has its line only when it ends the process (ADR-265, ADR-268). One in a VM
 * host's protected-mode run ends the run instead, whatever the code (ADR-334).
 */
void process_fault(TrapFrame *frame, uint32_t cr2)
{
#ifdef CONFIG_VM86
    if (vm86_protected_running()) {
        vm86_protected_fault(frame, cr2);
    }
#endif

    /* A stack's next page, given at the first touch: nothing the program hears of. */
    thread_stack_reach_t reached = reach_stack(frame, cr2);

    if (reached == ThreadStackGiven) {
        return;
    }

    Thread *thread = thread_current();
    uint32_t code = reached == ThreadStackEnds ? STATUS_STACK_OVERFLOW : exception_code(frame);
    uint32_t eip = frame->eip;
    bool flat = TRAP_FRAME_SELECTOR(frame->cs) == GDT_SELECTOR_USER_CODE &&
                TRAP_FRAME_SELECTOR(frame->user_ss) == GDT_SELECTOR_USER_DATA;
    uint32_t record;

    flush_output();

    if (flat) {
        report_fault(frame, eip, cr2);
    }

    if (!current()->running) {
        panic("a ring 3 exception was raised with no process running");
    }

    /* Where the breakpoint's trap would have left the thread: after the instruction. */
    if (code == EXCEPTION_BREAKPOINT) {
        frame->eip += breakpoint_length(frame);
    }

    if (current()->component == NULL && thread != NULL &&
        seh_fault_deliver(frame, code, cr2, &record)) {
        thread->fault_record = record;
        thread->fault_code = code;
        return;
    }

    if (!flat) {
        report_fault(frame, eip, cr2);
    }

    serial_write("PROCESS_EXIT: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" reason=exception code=");
    serial_write_hex8(code);
    serial_putc('\n');

    current()->exception_code = code;
    current()->exit_code = PROCESS_ABNORMAL_EXIT_CODE;
    current()->faulted = true;
    end(current());

    thread_exit();
}

void process_report_stub(uint32_t name_address)
{
    char name[64];

    if (process_user_string(name, sizeof(name), (const char *) (uintptr_t) name_address) !=
        UserAccessOk) {
        memcpy(name, "(unreadable)", sizeof("(unreadable)"));
    }
    /* The name stays on its line, so a program cannot write a verdict line (ADR-029). */
    for (char *c = name; *c != '\0'; c++) {
        if (*c < ' ' || *c > '~') {
            *c = '?';
        }
    }
    process_log_stub(name);
}

void process_log_stub(const char *name)
{
    flush_output();
    serial_write("DLL_STUB: ");
    serial_write_line(name);
}

__attribute__((noreturn)) void process_end_unhandled(uint32_t code, uint32_t record)
{
    const Thread *thread = thread_current();

    if (thread == NULL || thread->fault_record != record || thread->fault_code != code) {
        process_raise(code);
    }

    flush_output();

    serial_write("PROCESS_EXIT: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" reason=exception code=");
    serial_write_hex8(code);
    serial_putc('\n');

    current()->exception_code = code;
    current()->exit_code = PROCESS_ABNORMAL_EXIT_CODE;
    current()->faulted = true;
    end(current());

    thread_exit();
}

__attribute__((noreturn)) void process_raise(uint32_t code)
{
    const Thread *thread = thread_current();

    flush_output();

    serial_write("USER_EXCEPTION: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" tid=");
    serial_write_dec(thread != NULL ? thread->tid : 0);
    serial_write(" raised code=");
    serial_write_hex8(code);
    serial_putc('\n');

    serial_write("PROCESS_EXIT: pid=");
    serial_write_dec(process_id(current()));
    serial_write(" reason=exception code=");
    serial_write_hex8(code);
    serial_putc('\n');

    if (!current()->running) {
        panic("an exception was raised with no process running");
    }

    current()->exception_code = code;
    current()->exit_code = PROCESS_ABNORMAL_EXIT_CODE;
    current()->faulted = true;
    end(current());

    thread_exit();
}

__attribute__((noreturn)) void process_unimplemented(const char *name)
{
    flush_output();

    serial_write("K32_UNIMPLEMENTED: ");
    serial_write_line(name);

    if (!current()->running) {
        panic("an unimplemented Win32 entry point was reached outside a process");
    }

    /*
     * The caller never got an answer, so the run must not look like an
     * ordinary termination; whoever asks for the code reads what a process the
     * system ended reads (PROVISIONAL, as for an abort).
     */
    current()->exit_code = PROCESS_ABNORMAL_EXIT_CODE;
    current()->failed = true;
    end(current());

    thread_exit();
}
