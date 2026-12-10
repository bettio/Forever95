/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16HOST.EXE: one 16-bit Windows task in a process of its own (ADR-269,
 * ADR-278). The kernel starts it for an NE program and gives it the file
 * (0xF029); it loads the program on its own LDT, answers the system
 * modules' entries the program calls, and ends with the task's code. A
 * windowed program, so it has no console: DOS's standard handles are the
 * process's own, which the boot's are (APP_STDOUT).
 */

#include "command.h"
#include "cpu.h"
#include "dos.h"
#include "dos_os.h"
#include "pm16.h"
#include "segments.h"
#include "w16_global.h"
#include "w16_handlers.h"
#include "w16_host.h"
#include "w16_load.h"
#include "w16_modules.h"
#include "w16_ne.h"
#include "w16_system.h"
#include "w16_task.h"
#include "win32.h"

#define SYSCALL_FOREIGN_PROGRAM 0xF029UL
#define PROGRAM_NE 3UL
#define PATH_SIZE 260

typedef struct
{
    DWORD kind;
    DWORD address;
    DWORD size;
} ForeignProgram;

/* Statics, so they start zeroed with no C runtime to zero them, and stay off the stack. */
static Vm vm;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static W16Ne ne;
static W16Loaded loaded;
static DosHandles handles;
static char path[PATH_SIZE];
static char short_path[PATH_SIZE];
static char tail[COMMAND_TAIL_MAX + 1];

void WinMainCRTStartup(void);

static BOOL foreign_program(ForeignProgram *program)
{
    DWORD answer = SYSCALL_FOREIGN_PROGRAM;
    ForeignProgram *block = program;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer == 1 && program->kind == PROGRAM_NE;
}

/* The environment's strings and the NUL ending them. */
static uint32_t strings_size(const char *strings)
{
    uint32_t at = 0;

    while (strings[at] != '\0' || strings[at + 1U] != '\0') {
        at++;
    }

    return at + 2U;
}

/* A constant entry not built, said as an entry is when called: MODULE!NAME. */
static void say_constant(w16_module_t module, const W16Export *entry)
{
    char name[48];
    uint32_t at = 0;
    const char *part = w16_modules[module].name;

    while (*part != '\0' && at < sizeof(name) - 2U) {
        name[at++] = *part++;
    }
    name[at++] = '!';
    part = w16_export_name(module, entry);
    while (*part != '\0' && at < sizeof(name) - 1U) {
        name[at++] = *part++;
    }
    name[at] = '\0';
    dos_os_stub(&handles, name);
}

/*
 * An import from KERNEL, USER, GDI or KEYBOARD: the stub of its entry in the
 * module's block, built or not; a constant's value, 0 and said once until it
 * is built. A name Windows 95's module lacks binds to ordinal 0's stub, which
 * names itself when called (PROVISIONAL).
 */
static bool resolve(void *context, const char *module, uint32_t module_length, uint16_t ordinal,
                    const char *name, uint32_t name_length, W16Target *out)
{
    w16_module_t which;
    const W16Export *entry;

    (void) context;
    if (!w16_module_named(module, module_length, &which)) {
        return false;
    }
    if (ordinal == 0) {
        entry = w16_export_named(which, name, name_length);
        ordinal = entry != NULL ? entry->ordinal : 0;
    }
    entry = w16_export_at(which, ordinal);
    if (entry != NULL && (entry->flags & W16_EXPORT_CONSTANT) != 0) {
        out->constant = true;
        if (which != W16ModuleKernel || !k16_constant(ordinal, &out->value)) {
            say_constant(which, entry);
        }
        return true;
    }
    out->constant = false;

    return w16_system_target(&host, which, ordinal, &out->selector, &out->offset);
}

static const W16Imports imports = {resolve, NULL};

/* Each system module's block of stubs, one for every ordinal its table goes to. */
static BOOL make_entries(void)
{
    for (uint32_t module = 0; module < W16ModuleCount; module++) {
        const W16Module *table = &w16_modules[module];
        uint32_t count = (uint32_t) table->exports[table->count - 1U].ordinal + 1U;

        if (!cpu_entries_make(&vm, W16_ENTRY_INDEX(module, 0), count, &host.entries[module])) {
            return FALSE;
        }
        host.registries[module] = &w16_registries[module];
    }

    return TRUE;
}

/*
 * Interrupts, ports and HLT are DOS's, as the DOS host serves them: INT 21h,
 * INT 20h's end, INT 3 and HLT going on as with no debugger (W1), anything
 * else said once.
 */
static cpu_next_t on_interrupt(Vm *machine, uint8_t vector, GuestRegs *regs)
{
    return dos_callouts.interrupt(machine, vector, regs);
}

static cpu_next_t on_port(Vm *machine, uint16_t port, GuestRegs *regs)
{
    return dos_callouts.port(machine, port, regs);
}

static cpu_next_t on_halt(Vm *machine, GuestRegs *regs)
{
    return dos_callouts.halt(machine, regs);
}

/* Any other fault ends the task, as the exception the host raises names it (PROVISIONAL: G3c). */
static cpu_next_t on_fault(Vm *machine, const CpuEvent *event, GuestRegs *regs)
{
    (void) machine;
    (void) regs;
    host.dos.faulted = true;
    host.dos.fault_vector = event->vector;

    return CpuStop;
}

static const CpuCallouts callouts = {
    .interrupt = on_interrupt,
    .port = on_port,
    .halt = on_halt,
    .fault = on_fault,
    .entry = w16_entry,
};

/* What the system has free, its physical memory (PROVISIONAL: B8 measures GetFreeSpace's). */
static uint32_t free_memory(void *context)
{
    MEMORYSTATUS status;

    (void) context;
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);

    return status.dwAvailPhys;
}

/* A path made full and absolute, as the system makes it. */
static uint32_t os_full_path(void *context, const char *path, char *full_out, uint32_t size)
{
    char *part = 0;

    (void) context;

    return GetFullPathNameA(path, size, full_out, &part);
}

/* KERNEL's drive kinds: a CD-ROM is a remote drive, as Windows 95 answered (W1). */
static uint16_t os_drive_type(void *context, uint8_t drive)
{
    char root[4] = {(char) ('A' + drive), ':', '\\', '\0'};
    UINT kind;

    (void) context;
    if (drive >= 26U) {
        return 0;
    }
    kind = GetDriveTypeA(root);
    switch (kind) {
    case DRIVE_REMOVABLE:
    case DRIVE_FIXED:
    case DRIVE_REMOTE:
        return (uint16_t) kind;
    case DRIVE_CDROM:
        return DRIVE_REMOTE;
    case DRIVE_RAMDISK:
        return DRIVE_FIXED;
    default:
        return 0;
    }
}

static uint32_t os_windows_directory(void *context, char *out, uint32_t size)
{
    (void) context;

    return GetWindowsDirectoryA(out, size);
}

static uint32_t os_system_directory(void *context, char *out, uint32_t size)
{
    (void) context;

    return GetSystemDirectoryA(out, size);
}

static uint32_t os_profile_string(void *context, const char *section, const char *key,
                                  const char *fallback, char *out, uint32_t size, const char *file)
{
    (void) context;
    if (file == NULL) {
        return GetProfileStringA(section, key, fallback, out, size);
    }

    return GetPrivateProfileStringA(section, key, fallback, out, size, file);
}

static uint32_t os_profile_int(void *context, const char *section, const char *key,
                               int32_t fallback, const char *file)
{
    (void) context;
    if (file == NULL) {
        return GetProfileIntA(section, key, fallback);
    }

    return GetPrivateProfileIntA(section, key, fallback, file);
}

static bool os_profile_write(void *context, const char *section, const char *key, const char *value,
                             const char *file)
{
    (void) context;
    if (file == NULL) {
        return WriteProfileStringA(section, key, value) != FALSE;
    }

    return WritePrivateProfileStringA(section, key, value, file) != FALSE;
}

static void os_debug_string(void *context, const char *text)
{
    (void) context;
    OutputDebugStringA(text);
}

static void os_yield(void *context)
{
    (void) context;
    Sleep(0);
}

static const W16Os w16_os = {
    .stub = dos_os_stub,
    .free_memory = free_memory,
    .full_path = os_full_path,
    .drive_type = os_drive_type,
    .windows_directory = os_windows_directory,
    .system_directory = os_system_directory,
    .profile_string = os_profile_string,
    .profile_int = os_profile_int,
    .profile_write = os_profile_write,
    .debug_string = os_debug_string,
    .yield = os_yield,
};

/* INT 2Fh's functions Windows 95 answers a 16-bit program itself. */
static bool on_dos_interrupt(void *context, Vm *machine, uint8_t vector, GuestRegs *regs,
                             cpu_next_t *next_out)
{
    (void) context;
    (void) machine;
    if (vector != 0x2F || !w16_int2f(regs)) {
        return false;
    }
    *next_out = CpuGoOn;

    return true;
}

static bool on_port_in(void *context, uint16_t port, uint8_t *value_out)
{
    (void) context;

    return w16_port_in(port, value_out);
}

static bool on_port_out(void *context, uint16_t port, uint8_t value)
{
    (void) context;
    (void) value;

    return w16_port_out(port);
}

/* DOS's system: the DOS host's handles and stubs, and what Windows 95 answers beyond DOS. */
static const DosOs w16_dos_os = {
    .write = dos_os_write,
    .stub = dos_os_stub,
    .file_open = dos_os_file_open,
    .file_read = dos_os_file_read,
    .file_write = dos_os_file_write,
    .file_seek = dos_os_file_seek,
    .file_close = dos_os_file_close,
    .file_time = dos_os_file_time,
    .path_delete = dos_os_path_delete,
    .path_rename = dos_os_path_rename,
    .path_attributes = dos_os_path_attributes,
    .dir_make = dos_os_dir_make,
    .dir_remove = dos_os_dir_remove,
    .dir_set = dos_os_dir_set,
    .dir_get = dos_os_dir_get,
    .drive_get = dos_os_drive_get,
    .drive_set = dos_os_drive_set,
    .drive_space = dos_os_drive_space,
    .find_first = dos_os_find_first,
    .find_next = dos_os_find_next,
    .find_close = dos_os_find_close,
    .local_time = dos_os_local_time,
    .interrupt = on_dos_interrupt,
    .port_in = on_port_in,
    .port_out = on_port_out,
};

/* The vectors' default handlers, HLT then IRET for each, in a code segment of the host's. */
static uint16_t make_stubs(void)
{
    static const uint8_t stub[2] = {0xF4, 0xCF};
    uint16_t handle = w16_global_alloc_code(&global, 256U * sizeof(stub));
    uint16_t selector = w16_global_selector(handle);

    if (handle == 0) {
        return 0;
    }
    for (uint32_t vector = 0; vector < 256U; vector++) {
        if (!cpu_write(&vm, selector, vector * sizeof(stub), stub, sizeof(stub))) {
            return 0;
        }
    }

    return selector;
}

static DWORD exception_of(uint32_t vector)
{
    switch (vector) {
    case 0:
        return EXCEPTION_INT_DIVIDE_BY_ZERO;
    case 6:
        return EXCEPTION_ILLEGAL_INSTRUCTION;
    default:
        return EXCEPTION_ACCESS_VIOLATION;
    }
}

/* The program's path, as KERNEL keeps a module's: its short form (PROVISIONAL: B8). */
static const char *program_path(void)
{
    if (GetModuleFileNameA(0, path, sizeof(path)) == 0) {
        return NULL;
    }
    if (GetShortPathNameA(path, short_path, sizeof(short_path)) == 0) {
        return path;
    }

    return short_path;
}

static uint16_t show_command(void)
{
    STARTUPINFOA startup;

    GetStartupInfoA(&startup);

    return (startup.dwFlags & STARTF_USESHOWWINDOW) != 0 ? startup.wShowWindow : SW_SHOWNORMAL;
}

void WinMainCRTStartup(void)
{
    ForeignProgram program;
    CommandSplit split;
    GuestRegs regs;
    uint32_t length = 0;

    if (!foreign_program(&program)) {
        ExitProcess(W16_EXIT_NO_PROGRAM);
    }
    if (command_split(GetCommandLineA(), &split)) {
        length = command_tail(&split, tail);
    }
    if (!pm16_start(&vm, &segments)) {
        ExitProcess(W16_EXIT_NO_BACKEND);
    }
    w16_global_start(&global, &vm);
    handles.output = GetStdHandle(STD_OUTPUT_HANDLE);
    handles.error = GetStdHandle(STD_ERROR_HANDLE);
    host.vm = &vm;
    host.global = &global;
    host.os = &w16_os;
    host.os_context = &handles;
    host.ne = &ne;
    host.path = program_path();

    const char *strings = GetEnvironmentStrings();
    uint16_t stubs = make_stubs();

    if (stubs == 0 || !make_entries() ||
        w16_ne_read((const uint8_t *) program.address, program.size, &ne) != W16NeOk ||
        w16_load(&global, &ne, &imports, &loaded) != W16LoadOk ||
        !w16_task_lay(&global, &ne, &loaded, tail, length, strings, strings_size(strings),
                      show_command(), &host.task)) {
        ExitProcess(W16_EXIT_NOT_LOADED);
    }
    host.module = loaded.module;
    /* DOS's state is the host's first member, so its callouts and the host's share one context. */
    dos_start(&vm, &host.dos, &w16_dos_os, &handles, host.task.psp);
    dos_protected(&host.dos, stubs);
    vm.callouts = &callouts;
    vm.callouts_context = &host;
    w16_task_entry(&host.task, &regs);
    if (!cpu_run(&vm, &regs)) {
        ExitProcess(W16_EXIT_NOT_RUN);
    }
    if (host.ended) {
        ExitProcess(host.exit_code);
    }
    if (host.dos.faulted) {
        RaiseException(exception_of(host.dos.fault_vector), EXCEPTION_NONCONTINUABLE, 0, 0);
    }
    ExitProcess(host.dos.exit_code);
}
