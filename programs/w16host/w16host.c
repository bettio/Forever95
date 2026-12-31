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

#include "bios_clock.h"
#include "command.h"
#include "cpu.h"
#include "decode16.h"
#include "dos.h"
#include "dos_calls.h"
#include "dos_os.h"
#include "fault16.h"
#include "faultbox.h"
#include "long_os.h"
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
#include "w16_win32.h"
#include "win32.h"

/* Room for a setting of the country's, a long date's form the longest. */
#define COUNTRY_SETTING_SIZE 80U
#define SYSCALL_FOREIGN_PROGRAM 0xF029UL
#define SYSCALL_BOOT_MODULE 0xF090UL
#define PROGRAM_NE 3UL
#define PATH_SIZE 260

typedef struct
{
    DWORD kind;
    DWORD address;
    DWORD size;
} ForeignProgram;

/* What 0xF090 reads: a boot module's name, and where its bytes go. */
typedef struct
{
    DWORD name;
    DWORD buffer;
    DWORD size;
} BootModuleBlock;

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
 * An import from a 16-bit library, which is loaded by then, or from the
 * program itself: a library may call the one it was written for by its
 * exports (run.w16_owner).
 */
static bool resolve_library(const char *module, uint32_t module_length, uint16_t ordinal,
                            const char *name, uint32_t name_length, W16Target *out)
{
    const W16Ne *image = host.ne;
    const W16Loaded *segments_of = host.loaded;

    if (!w16_is_program(&host, module, module_length)) {
        int32_t found = w16_library_imported(&host, module, module_length);

        if (found < 0) {
            return false;
        }
        image = &host.libraries[found]->ne;
        segments_of = &host.libraries[found]->loaded;
    }
    if (ordinal == 0) {
        ordinal = w16_ne_ordinal_named(image, name, name_length);
    }

    return ordinal != 0 && w16_load_entry(image, segments_of, ordinal, out);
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
        return resolve_library(module, module_length, ordinal, name, name_length, out);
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
    host.float_wanted = host.float_wanted || which == W16ModuleWin87em;

    return w16_system_target(&host, which, ordinal, &out->selector, &out->offset);
}

static const W16Imports imports = {resolve, NULL};

/*
 * A program that lacks a library does not start, nor one whose file cannot be
 * loaded, @p error what is wrong with its header; and nobody else can tell its
 * user: whoever started it saw this host start (run.w16_nolib).
 */
static void say_not_started(const char *path, w16_ne_error_t error)
{
    char text[3U * W16_LIBRARY_PATH_SIZE + 160U];
    char system[W16_LIBRARY_PATH_SIZE];
    const char *name = path;

    for (const char *at = path; *at != '\0'; at++) {
        name = *at == '\\' ? at + 1 : name;
    }
    if (GetSystemDirectoryA(system, sizeof(system)) == 0) {
        system[0] = '\0';
    }
    if (host.missing_library[0] != '\0') {
        (void) wsprintfA(text,
                         "%s needs the library %s, which is not there. It belongs beside the "
                         "program or into %s.",
                         path, host.missing_library, system);
    } else {
        (void) wsprintfA(text,
                         error == W16NeLoadsItself
                             ? "%s brings a loader of its own, which Forever95 cannot run yet."
                             : "%s could not be loaded. Its file may be damaged.",
                         path);
    }
    (void) MessageBoxA(NULL, text, name, MB_OK | MB_ICONEXCLAMATION);
}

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

    return cpu_entries_make(&vm, W16_ENTRY_INDEX(W16_ENTRY_THUNKS, 0), W16_ENTRY_FAULT_BACK + 1U,
                            &host.thunk_entries)
               ? TRUE
               : FALSE;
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

/* A module's name: eight letters at most. */
#define MODULE_NAME_SIZE 9U

/* What a fault did, in the fatal box's details: our words (ADR-295). */
static const char *const fault_words[] = {
    [Fault16PageFault] = "caused a page fault",
    [Fault16GeneralProtection] = "caused a general protection fault",
    [Fault16InvalidInstruction] = "ran an invalid instruction",
    [Fault16DivideError] = "divided by zero",
    [Fault16StackFault] = "caused a stack fault",
};

static const char *file_part(const char *path)
{
    const char *part = path;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            part = at + 1;
        }
    }

    return part;
}

/* Which of a module's code segments CS is, by its number from 1; 0 for none of its. */
static void copy_name(char *out, const char *name, uint32_t length)
{
    uint32_t at = 0;

    for (; at < length && name[at] != '\0' && at + 1U < MODULE_NAME_SIZE; at++) {
        out[at] = name[at];
    }
    out[at] = '\0';
}

static uint16_t segment_number(const W16Loaded *loaded, uint16_t count, uint16_t cs)
{
    for (uint16_t i = 0; i < count; i++) {
        if (loaded->selectors[i] == cs) {
            return (uint16_t) (i + 1U);
        }
    }

    return 0;
}

/*
 * The fatal box for a fault at CS:IP (ADR-295): where, in the task's module or
 * a library's, by the segment's number; the registers and the bytes there. It
 * is shown on the faulting thread, owned by no window; until it closes no
 * 16-bit code runs.
 */
/* Whose code CS is, the task's or a library's: its module's name, its file's path, the segment. */
static uint16_t fault_place(const GuestRegs *regs, char *module, const char **path_out)
{
    const char *name = 0;
    uint32_t length = 0;
    uint16_t segment = segment_number(host.loaded, host.ne->segment_count, regs->cs);

    module[0] = '\0';
    *path_out = host.path;
    if (w16_ne_module_name(host.ne, &name, &length)) {
        copy_name(module, name, length);
    }
    for (uint32_t i = 0; segment == 0 && i < host.library_count; i++) {
        const W16Library *library = host.libraries[i];

        if (library->used) {
            segment = segment_number(&library->loaded, library->ne.segment_count, regs->cs);
            if (segment != 0) {
                copy_name(module, library->name, library->name_length);
                *path_out = library->path;
            }
        }
    }

    return segment;
}

/* The bytes at CS:IP, up to @p size of them; how many there are before the segment's end. */
static uint32_t code_at(Vm *machine, const GuestRegs *regs, uint8_t *bytes, uint32_t size)
{
    uint32_t count = 0;

    while (count < size && cpu_read(machine, regs->cs, (regs->eip + count) & DOS_OFFSET_MASK,
                                    &bytes[count], 1)) {
        count++;
    }

    return count;
}

/* A fault as the table takes it: whose code it is in, the instruction at CS:IP, its segments. */
static Fault16Event fault_event(Vm *machine, const CpuEvent *event, const GuestRegs *regs)
{
    char module[MODULE_NAME_SIZE];
    const char *path;
    Fault16Event fault = {
        .vector = event->vector,
        .in_module = fault_place(regs, module, &path) != 0,
        .selectors = {regs->es, regs->cs, regs->ss, regs->ds, regs->fs, regs->gs},
    };

    fault.decoded = decode_at(machine, regs, &fault.instruction);
    (void) code_at(machine, regs, fault.bytes, sizeof(fault.bytes));

    return fault;
}

/*
 * The fatal box's owner: a hidden window, so that the box has no taskbar
 * button, as Windows 95's has none (W3's x07), while its caption stays a
 * full one.
 */
static HWND fatal_owner(void)
{
    static HWND owner;

    if (owner == 0 || !IsWindow(owner)) {
        owner = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 0, 0, 0, 0, GetModuleHandleA(0), 0);
    }

    return owner;
}

static void show_fatal(Vm *machine, const GuestRegs *regs, fault16_kind_t kind)
{
    static char text[FAULTBOX_DETAILS_SIZE];
    FaultBoxDetails details;
    char module[MODULE_NAME_SIZE];
    const char *path;
    uint16_t segment = fault_place(regs, module, &path);

    details.module = module;
    details.file = file_part(path);
    details.what = fault_words[kind];
    details.segment = segment;
    details.offset = regs->eip;
    details.regs = *regs;
    details.byte_count = code_at(machine, regs, details.bytes, FAULTBOX_BYTES);
    (void) faultbox_details(&details, text, sizeof(text));
    host.boxing = true;
    faultbox_show(fatal_owner(), module, text);
    host.boxing = false;
}

/* The white box's question for a fault, our words in the shape of W3's x10. */
#define FAULT_QUESTION                                                                             \
    "An error stopped your program. To try to go on, click Ignore,\n"                              \
    "then save your work under a new name. To end the program, click Close.\n"                     \
    "Anything you entered since your last save is lost."

/*
 * The table's question (W3's x10): the white box, captioned with the module's
 * name, Close the default. Whether it was Ignore; Close is the fatal box's,
 * after.
 */
static bool is_ignored(const GuestRegs *regs)
{
    static const uint16_t codes[3] = {SEB_CLOSE | SEB_DEFBUTTON, SEB_IGNORE, 0};
    char module[MODULE_NAME_SIZE];
    char caption[FAULTBOX_CAPTION_SIZE];
    const char *path;

    (void) fault_place(regs, module, &path);
    faultbox_caption(module, caption, sizeof(caption));

    return w16_white_box(&host, caption, FAULT_QUESTION, codes) == 2;
}

/* The task's end by a fault of @p vector: the fatal box, then no more of its code. */
static cpu_next_t stop_at_fault(Vm *machine, const GuestRegs *regs, fault16_kind_t kind,
                                uint32_t vector)
{
    show_fatal(machine, regs, kind);
    host.dos.faulted = true;
    host.dos.fault_vector = vector;

    return CpuStop;
}

/*
 * A fault in the task's code that TOOLHELP told nobody of, or whose routine
 * would not have it: a handler the task set for it with INT 21h's 25h comes
 * first, as Windows keeps a task's INT 0 its own (ADR-297; the frame it gets
 * is PROVISIONAL, B8). Then Windows 95's fault table (ADR-959): a question,
 * the white box, goes on past the instruction when Ignore is chosen; what the
 * table ends the task with, or Close, shows the fatal box first.
 */
static cpu_next_t answer_fault(Vm *machine, const CpuEvent *event, GuestRegs *regs)
{
    cpu_next_t next;

    if (dos_own_fault(machine, event, regs, &next)) {
        return next;
    }

    Fault16Event fault = fault_event(machine, event, regs);
    Fault16Answer answer = fault16_answer(&fault);

    if (answer.action == Fault16Skip || (answer.action == Fault16Ask && is_ignored(regs))) {
        fault16_pass_over(&fault, regs);
        return CpuGoOn;
    }

    return stop_at_fault(machine, regs, answer.kind, event->vector);
}

static cpu_next_t os_fault_answer(void *context, uint32_t vector, GuestRegs *regs)
{
    const CpuEvent event = {.vector = vector};

    (void) context;

    return answer_fault(&vm, &event, regs);
}

/*
 * A fault in the task's code. The program's own routine for them hears of it
 * by the name that Windows 95 has for it (run.w16_faultcall), a null selector's
 * a general protection fault wherever the processor looked at no selector
 * (PROVISIONAL).
 */
static cpu_next_t on_fault(Vm *machine, const CpuEvent *event, GuestRegs *regs)
{
    static const uint16_t numbers[] = {
        [Fault16PageFault] = 14,  [Fault16GeneralProtection] = 13, [Fault16InvalidInstruction] = 6,
        [Fault16DivideError] = 0, [Fault16StackFault] = 12,
    };

    if (event->vector == FAULT16_COPROCESSOR && w16_float_error(&host, regs)) {
        return CpuGoOn;
    }
    if (host.fault_routine != 0) {
        Fault16Event fault = fault_event(machine, event, regs);

        if (w16_fault_told(&host, regs, numbers[fault16_answer(&fault).kind])) {
            return CpuGoOn;
        }
    }

    return answer_fault(machine, event, regs);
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

/* A path made full and absolute, as the system makes it, each drive with its own directory. */
static uint32_t os_full_path(void *context, const char *path, char *full_out, uint32_t size)
{
    char whole[DOS_OS_WHOLE_SIZE];
    char *part = 0;

    (void) context;

    return GetFullPathNameA(dos_os_whole(path, whole), size, full_out, &part);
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
    char setting[COUNTRY_SETTING_SIZE];

    (void) context;
    if (w16_country_setting(file, section, key, setting, sizeof(setting))) {
        fallback = setting;
    }
    if (file == NULL) {
        return GetProfileStringA(section, key, fallback, out, size);
    }

    return GetPrivateProfileStringA(section, key, fallback, out, size, file);
}

static uint32_t os_profile_int(void *context, const char *section, const char *key,
                               int32_t fallback, const char *file)
{
    char setting[COUNTRY_SETTING_SIZE];

    (void) context;
    if (w16_country_setting(file, section, key, setting, sizeof(setting))) {
        fallback = 0;
        for (uint32_t at = 0; setting[at] >= '0' && setting[at] <= '9'; at++) {
            fallback = fallback * 10 + (setting[at] - '0');
        }
    }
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

/*
 * 16-bit Windows gives a new program the processor until it lets others run
 * for the first time or ends, and only then do WinExec and LoadModule come
 * back (gui.w16_loadmod). Each program is a process here, so it says when that
 * is by an event named after its process, which whichever is first makes.
 */
static HANDLE begun_event(DWORD process)
{
    char name[] = "W16HOST begun 00000000";

    for (uint32_t at = sizeof(name) - 2U; process != 0; at--) {
        name[at] = "0123456789ABCDEF"[process & 15U];
        process >>= 4;
    }

    return CreateEventA(0, TRUE, FALSE, name);
}

static void os_lets_run(void *context)
{
    /* Kept until the process ends, for the one that started it to find. */
    static HANDLE begun;

    (void) context;
    if (begun == 0) {
        begun = begun_event(GetCurrentProcessId());
        (void) SetEvent(begun);
    }
}

static void os_yield(void *context)
{
    os_lets_run(context);
    Sleep(0);
}

/* How often it is asked whether the new program waits for a message, and how long at most. */
#define BEGIN_LOOK 20U
#define BEGIN_MOST 30000U
#define NO_MESSAGE 0xFFFFU

/*
 * Until the new program lets others run, waits for a message or ends. What it
 * asks this program's windows meanwhile is answered inside the call, as there.
 * Windows 95 waited as long as the program worked (0.4 s were tried), here it
 * is half a minute at most (PROVISIONAL).
 */
static void wait_until_begun(const PROCESS_INFORMATION *process)
{
    HANDLE waits[2] = {process->hProcess, begun_event(process->dwProcessId)};
    DWORD start = GetTickCount();
    MSG msg;

    while (GetTickCount() - start < BEGIN_MOST) {
        DWORD came = MsgWaitForMultipleObjects(2, waits, FALSE, BEGIN_LOOK, QS_SENDMESSAGE);

        if (came == WAIT_OBJECT_0 + 2U) {
            /* A look for a message there is none of: only what was sent is delivered. */
            (void) PeekMessageA(&msg, 0, NO_MESSAGE, NO_MESSAGE, PM_NOREMOVE | PM_NOYIELD);
        } else if (came != WAIT_TIMEOUT || WaitForInputIdle(process->hProcess, 0) == 0) {
            break;
        }
    }
    CloseHandle(waits[1]);
}

static DWORD boot_module(const char *name, uint8_t *buffer, DWORD size)
{
    BootModuleBlock block = {(DWORD) (uintptr_t) name, (DWORD) (uintptr_t) buffer, size};
    DWORD answer = SYSCALL_BOOT_MODULE;
    BootModuleBlock *pointer = &block;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(pointer) : : "edx", "memory", "cc");

    return answer;
}

/*
 * A library no drive has, from the boot's module of its file's name
 * (ADR-540), as the kernel answers a PE program's DLL from its catalog
 * (ADR-200): a program booted straight finds the libraries beside it.
 */
static bool read_module(const char *path, const uint8_t **bytes_out, uint32_t *size_out)
{
    const char *name = path;
    DWORD size;
    uint8_t *bytes;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            name = at + 1;
        }
    }
    size = boot_module(name, 0, 0);
    if (size == 0) {
        return false;
    }
    bytes = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (bytes == 0) {
        return false;
    }
    if (boot_module(name, bytes, size) != size) {
        VirtualFree(bytes, 0, MEM_RELEASE);
        return false;
    }
    *bytes_out = bytes;
    *size_out = size;

    return true;
}

/* A library's file, read whole into memory of its own. */
static bool os_read_file(void *context, const char *path, const uint8_t **bytes_out,
                         uint32_t *size_out)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0);
    DWORD size;
    DWORD done = 0;
    uint8_t *bytes = 0;

    (void) context;
    if (file == INVALID_HANDLE_VALUE) {
        return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES &&
               read_module(path, bytes_out, size_out);
    }
    size = GetFileSize(file, 0);
    if (size != 0 && size != 0xFFFFFFFFUL) {
        bytes = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    }
    if (bytes == 0 || !ReadFile(file, bytes, size, &done, 0) || done != size) {
        if (bytes != 0) {
            VirtualFree(bytes, 0, MEM_RELEASE);
        }
        CloseHandle(file);
        return false;
    }
    CloseHandle(file);
    *bytes_out = bytes;
    *size_out = size;

    return true;
}

static void *os_memory(void *context, void *old, uint32_t size)
{
    (void) context;

    return old == NULL ? HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size)
                       : HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, old, size);
}

static void os_free_file(void *context, const uint8_t *bytes)
{
    (void) context;
    VirtualFree((void *) bytes, 0, MEM_RELEASE);
}

/* What a program file is, by its headers: NE a 16-bit Windows one, PE a 32-bit, else DOS. */
static uint8_t program_kind(const char *path)
{
    uint8_t bytes[0x40];
    uint8_t signature[2] = {0, 0};
    DWORD done = 0;
    uint8_t kind = W16ChildDos;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return kind;
    }
    if (ReadFile(file, bytes, sizeof(bytes), &done, 0) && done == sizeof(bytes) &&
        bytes[0] == 'M' && bytes[1] == 'Z') {
        DWORD header = (DWORD) bytes[0x3C] | ((DWORD) bytes[0x3D] << 8) |
                       ((DWORD) bytes[0x3E] << 16) | ((DWORD) bytes[0x3F] << 24);

        if (SetFilePointer(file, (LONG) header, 0, FILE_BEGIN) == header &&
            ReadFile(file, signature, sizeof(signature), &done, 0) && done == sizeof(signature)) {
            kind = signature[0] == 'N' && signature[1] == 'E'   ? W16ChildWin16
                   : signature[0] == 'P' && signature[1] == 'E' ? W16ChildWin32
                                                                : W16ChildDos;
        }
    }
    CloseHandle(file);

    return kind;
}

static bool os_start_program(void *context, const char *path, char *command, uint16_t show,
                             uint32_t *process_out, uint8_t *kind_out, uint16_t *error_out)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    uint8_t *bytes = (uint8_t *) &startup;

    (void) context;
    for (uint32_t at = 0; at < sizeof(startup); at++) {
        bytes[at] = 0;
    }
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = show;
    if (!CreateProcessA(path, command, 0, 0, FALSE, 0, 0, 0, &startup, &process)) {
        DWORD error = GetLastError();

        *error_out = error != 0 && error < 32U ? (uint16_t) error : 11U;
        return false;
    }
    CloseHandle(process.hThread);
    *process_out = (uint32_t) process.hProcess;
    *kind_out = program_kind(path);
    if (*kind_out == W16ChildWin16) {
        wait_until_begun(&process);
    }

    return true;
}

static bool os_process_alive(void *context, uint32_t process)
{
    (void) context;

    return WaitForSingleObject((HANDLE) process, 0) == WAIT_TIMEOUT;
}

static void os_convert(void *context, uint8_t *bytes, uint32_t count, bool to_ansi)
{
    (void) context;
    if (to_ansi) {
        OemToCharBuffA((const char *) bytes, (char *) bytes, count);
    } else {
        CharToOemBuffA((const char *) bytes, (char *) bytes, count);
    }
}

static void os_change_case(void *context, uint8_t *bytes, uint32_t count, bool upper)
{
    (void) context;
    if (upper) {
        CharUpperBuffA((char *) bytes, count);
    } else {
        CharLowerBuffA((char *) bytes, count);
    }
}

static int32_t os_system_metric(void *context, int32_t index)
{
    (void) context;

    return GetSystemMetrics(index);
}

static uint32_t os_tick_count(void *context)
{
    (void) context;

    return GetTickCount();
}

static uint16_t os_register_message(void *context, const char *name)
{
    (void) context;

    return (uint16_t) RegisterWindowMessageA(name);
}

static int32_t os_message_box(void *context, uint32_t owner, const char *text, const char *caption,
                              uint16_t type)
{
    (void) context;

    return MessageBoxA((HWND) (uintptr_t) owner, text, caption, type);
}

static int32_t os_shell_about(void *context, uint32_t hwnd, const char *app, const char *other,
                              uint32_t icon)
{
    (void) context;

    return ShellAboutA((HWND) (uintptr_t) hwnd, app, other, (HICON) (uintptr_t) icon);
}

static int os_white_box(void *context, const char *title, const char *text, const uint16_t *codes)
{
    (void) context;

    return w16_white_box(&host, title, text, codes);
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

static void os_exit(void *context, uint32_t code)
{
    (void) context;
    ExitProcess(code);
}

static void os_fault(void *context, uint32_t vector)
{
    (void) context;
    RaiseException(exception_of(vector), EXCEPTION_NONCONTINUABLE, 0, 0);
}

/*
 * The 32-bit thunks of 16-bit procedures (ADR-282): one page of this
 * process's code, made at the first thunk asked for, sixteen bytes a slot,
 * "mov eax, slot; jmp common", then common, which hands the slot and a
 * WNDPROC's four arguments to the personality and returns as a WNDPROC
 * returns, "ret 16". USER32 calls procedures by their 32-bit addresses, so
 * this is the one i386 code the host makes outside the backend.
 */
#define PROC32_STUB 16U
#define PROC32_PAGE ((W16_PROCS32 + 2U) * PROC32_STUB)

static uint8_t *proc32_page;

static uint32_t proc32_called(uint32_t slot, uint32_t hwnd, uint32_t message, uint32_t wparam,
                              uint32_t lparam)
{
    return w16_proc_call(&host, slot, hwnd, message, wparam, lparam);
}

static void put_bytes(uint8_t *out, const uint8_t *bytes, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        out[at] = bytes[at];
    }
}

static void put_dword(uint8_t *out, uint32_t value)
{
    for (uint32_t at = 0; at < 4U; at++) {
        out[at] = (uint8_t) (value >> (8U * at));
    }
}

static bool make_proc32_page(void)
{
    static const uint8_t common_head[] = {
        0xFF, 0x74, 0x24, 0x10, /* push dword [esp+16]: lParam */
        0xFF, 0x74, 0x24, 0x10, /* wParam */
        0xFF, 0x74, 0x24, 0x10, /* the message */
        0xFF, 0x74, 0x24, 0x10, /* the window */
        0x50,                   /* push eax: the slot */
        0xB8,                   /* mov eax, proc32_called */
    };
    static const uint8_t common_tail[] = {
        0xFF, 0xD0,       /* call eax */
        0x83, 0xC4, 0x14, /* add esp, 20 */
        0xC2, 0x10, 0x00, /* ret 16 */
    };
    uint8_t *page = VirtualAlloc(0, PROC32_PAGE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);

    if (page == NULL) {
        return false;
    }

    uint8_t *common = page + W16_PROCS32 * PROC32_STUB;

    put_bytes(common, common_head, sizeof(common_head));
    put_dword(common + sizeof(common_head), (uint32_t) (uintptr_t) proc32_called);
    put_bytes(common + sizeof(common_head) + 4U, common_tail, sizeof(common_tail));
    for (uint32_t slot = 0; slot < W16_PROCS32; slot++) {
        uint8_t *stub = page + slot * PROC32_STUB;

        stub[0] = 0xB8; /* mov eax, slot */
        put_dword(stub + 1, slot);
        stub[5] = 0xE9; /* jmp common */
        put_dword(stub + 6, (uint32_t) (common - (stub + 10)));
    }
    proc32_page = page;

    return true;
}

static uint32_t os_proc32(void *context, uint32_t slot)
{
    (void) context;
    if (proc32_page == NULL && !make_proc32_page()) {
        return 0;
    }

    return (uint32_t) (uintptr_t) (proc32_page + slot * PROC32_STUB);
}

static bool os_proc32_slot(void *context, uint32_t address, uint32_t *slot_out)
{
    uint32_t base = (uint32_t) (uintptr_t) proc32_page;

    (void) context;
    if (proc32_page == NULL || address < base || address - base >= W16_PROCS32 * PROC32_STUB ||
        (address - base) % PROC32_STUB != 0) {
        return false;
    }
    *slot_out = (address - base) / PROC32_STUB;

    return true;
}

/*
 * 32-bit memory of this process by its address, for the message mapping's
 * copies (ADR-282): a pointer a message carries may be anything, so each is
 * checked before it is read or written.
 */
static bool os_flat_read(void *context, uint32_t address, void *out, uint32_t size)
{
    const uint8_t *from = (const uint8_t *) (uintptr_t) address;
    uint8_t *to = out;

    (void) context;
    if (size != 0 && (address == 0 || IsBadReadPtr(from, size))) {
        return false;
    }
    for (uint32_t at = 0; at < size; at++) {
        to[at] = from[at];
    }

    return true;
}

static bool os_flat_write(void *context, uint32_t address, const void *bytes, uint32_t size)
{
    uint8_t *to = (uint8_t *) (uintptr_t) address;
    const uint8_t *from = bytes;

    (void) context;
    if (size != 0 && (address == 0 || IsBadWritePtr(to, size))) {
        return false;
    }
    for (uint32_t at = 0; at < size; at++) {
        to[at] = from[at];
    }

    return true;
}

static uint32_t os_flat_address(void *context, const void *pointer)
{
    (void) context;

    return (uint32_t) (uintptr_t) pointer;
}

static w16_control_t os_control_with(void *context, uint32_t proc, uint32_t hwnd);

static uint32_t os_call_proc(void *context, uint32_t proc, uint32_t hwnd, uint32_t message,
                             uint32_t wparam, uint32_t lparam)
{
    HWND window = (HWND) (uintptr_t) hwnd;
    uint32_t answer = 0;

    if (os_control_with(context, proc, hwnd) == W16ControlEdit &&
        w16_edit_handle(&host, window, message, wparam, &answer)) {
        return answer;
    }

    return (uint32_t) CallWindowProcA((WNDPROC) (uintptr_t) proc, window, message, wparam,
                                      (LPARAM) lparam);
}

static uint32_t os_send(void *context, uint32_t hwnd, uint32_t message, uint32_t wparam,
                        uint32_t lparam)
{
    (void) context;

    return (uint32_t) SendMessageA((HWND) (uintptr_t) hwnd, message, wparam, (LPARAM) lparam);
}

static uint32_t os_default_proc(void *context, uint32_t hwnd, uint32_t message, uint32_t wparam,
                                uint32_t lparam)
{
    (void) context;

    return (uint32_t) DefWindowProcA((HWND) (uintptr_t) hwnd, message, wparam, (LPARAM) lparam);
}

static bool os_is_window(void *context, uint32_t hwnd)
{
    (void) context;

    return IsWindow((HWND) (uintptr_t) hwnd) != FALSE;
}

typedef struct
{
    const char *name;
    w16_control_t control;
} ControlClass;

static const ControlClass control_classes[] = {
    {"Button", W16ControlButton},     {"Edit", W16ControlEdit},
    {"ListBox", W16ControlListBox},   {"ComboLBox", W16ControlListBox},
    {"ComboBox", W16ControlComboBox}, {"Static", W16ControlStatic},
};
#define CONTROL_CLASSES (sizeof(control_classes) / sizeof(control_classes[0]))

/* A list or combo box of data by its window's style: owner-drawn, with no HASSTRINGS. */
static w16_control_t with_data(w16_control_t control, HWND hwnd)
{
    LONG style = GetWindowLongA(hwnd, GWL_STYLE);
    bool owner_drawn = (style & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE)) != 0;

    if (control == W16ControlListBox && owner_drawn && (style & LBS_HASSTRINGS) == 0) {
        return W16ControlListBoxData;
    }
    if (control == W16ControlComboBox && owner_drawn && (style & CBS_HASSTRINGS) == 0) {
        return W16ControlComboBoxData;
    }

    return control;
}

/* The control a window is, by its class's name. */
static w16_control_t os_control_of(void *context, uint32_t hwnd)
{
    char name[16];

    (void) context;
    if (GetClassNameA((HWND) (uintptr_t) hwnd, name, sizeof(name)) == 0) {
        return W16ControlNone;
    }
    for (uint32_t index = 0; index < CONTROL_CLASSES; index++) {
        if (lstrcmpiA(name, control_classes[index].name) == 0) {
            return with_data(control_classes[index].control, (HWND) (uintptr_t) hwnd);
        }
    }

    return W16ControlNone;
}

/*
 * The control whose procedure @p proc is. A program's class over a control's
 * has a name of its own, as each of Visual Basic's: what it passes on is that
 * control's all the same.
 */
static w16_control_t os_control_with(void *context, uint32_t proc, uint32_t hwnd)
{
    static uint32_t procs[CONTROL_CLASSES];

    (void) context;
    for (uint32_t index = 0; index < CONTROL_CLASSES; index++) {
        WNDCLASSA wc;

        if (procs[index] == 0 && GetClassInfoA(NULL, control_classes[index].name, &wc)) {
            procs[index] = (uint32_t) (uintptr_t) wc.lpfnWndProc;
        }
        if (procs[index] == proc) {
            return with_data(control_classes[index].control, (HWND) (uintptr_t) hwnd);
        }
    }

    return W16ControlNone;
}

static void os_library_gone(void *context, uint32_t module)
{
    (void) context;
    w16_classes_forget(&host, module);
}

/*
 * An edit box inside a combo box is its child. A list that drops down is the
 * desktop's, and nothing says whose it is: any combo box in @p hwnd is taken
 * for the one that hands on.
 */
static bool os_combo_hands_on(void *context, uint32_t hwnd, uint32_t asker)
{
    HWND receiver = (HWND) (uintptr_t) hwnd;
    HWND parent = GetParent((HWND) (uintptr_t) asker);
    char name[16];

    if (parent == receiver || GetClassNameA((HWND) (uintptr_t) asker, name, sizeof(name)) == 0) {
        return false;
    }
    if (lstrcmpiA(name, "ComboLBox") == 0) {
        return FindWindowExA(receiver, NULL, "ComboBox", NULL) != NULL;
    }
    switch (os_control_of(context, (uint32_t) (uintptr_t) parent)) {
    case W16ControlComboBox:
    case W16ControlComboBoxData:
        return true;
    default:
        return false;
    }
}

typedef struct
{
    uint16_t low;
    HWND found;
} WindowSearch;

static BOOL WINAPI search_window(HWND hwnd, LPARAM lparam)
{
    WindowSearch *search = (WindowSearch *) lparam;

    if (((uintptr_t) hwnd & 0xFFFFU) == search->low) {
        search->found = hwnd;
        return FALSE;
    }

    return TRUE;
}

static BOOL WINAPI search_top_window(HWND hwnd, LPARAM lparam)
{
    WindowSearch *search = (WindowSearch *) lparam;

    if (search_window(hwnd, lparam)) {
        EnumChildWindows(hwnd, search_window, lparam);
    }

    return search->found == NULL;
}

/* Every process's windows, the top-level ones and all their descendants. */
static bool os_find_window(void *context, uint16_t low, uint32_t *hwnd_out)
{
    WindowSearch search = {low, NULL};

    (void) context;
    EnumWindows(search_top_window, (LPARAM) &search);
    *hwnd_out = (uint32_t) (uintptr_t) search.found;

    return search.found != NULL;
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
    .lets_run = os_lets_run,
    .read_file = os_read_file,
    .free_file = os_free_file,
    .memory = os_memory,
    .start_program = os_start_program,
    .process_alive = os_process_alive,
    .convert = os_convert,
    .change_case = os_change_case,
    .system_metric = os_system_metric,
    .tick_count = os_tick_count,
    .register_message = os_register_message,
    .message_box = os_message_box,
    .shell_about = os_shell_about,
    .white_box = os_white_box,
    .fault_answer = os_fault_answer,
    .exit = os_exit,
    .fault = os_fault,
    .is_window = os_is_window,
    .find_window = os_find_window,
    .control_of = os_control_of,
    .control_with = os_control_with,
    .combo_hands_on = os_combo_hands_on,
    .library_gone = os_library_gone,
    .proc32 = os_proc32,
    .proc32_slot = os_proc32_slot,
    .call_proc = os_call_proc,
    .default_proc = os_default_proc,
    .flat_read = os_flat_read,
    .flat_write = os_flat_write,
    .flat_address = os_flat_address,
    .send = os_send,
};

/* An emulator's FWAIT, which a library may call even with a coprocessor in the PC. */
#define FLOAT_WAIT_VECTOR 0x3DU

#define BIOS_CLOCK_VECTOR 0x1AU

#define DOS_VECTOR 0x21U
#define LONG_NAMES 0x71U

static DosLongNames long_names;

/*
 * INT 2Fh's functions Windows 95 answers a 16-bit program itself, the BIOS's
 * clock, and WIN87EM's INT 3Dh, a wait for the coprocessor. An error there
 * that the program has no handler for is asked about in the white box, as a
 * fault is.
 */
static bool on_dos_interrupt(void *context, Vm *machine, uint8_t vector, GuestRegs *regs,
                             cpu_next_t *next_out)
{
    if (vector == BIOS_CLOCK_VECTOR) {
        *next_out = CpuGoOn;
        return bios_clock_call(host.dos.os, context, regs);
    }
    if (vector == FLOAT_WAIT_VECTOR && host.float_block != 0) {
        *next_out = w16_float_wait(&host, regs) || is_ignored(regs)
                        ? CpuGoOn
                        : stop_at_fault(machine, regs, Fault16GeneralProtection,
                                        FAULT16_GENERAL_PROTECTION);
        return true;
    }
    /* DOS's calls with long names, which a Windows program has as a DOS one does
     * (gui.w16_longname). */
    if (vector == DOS_VECTOR && (regs->eax >> 8 & 0xFFU) == LONG_NAMES &&
        long_names_call(&long_names, machine, &host.dos, regs)) {
        dos_note_failure(&host.dos, regs);
        *next_out = CpuGoOn;
        return true;
    }
    if (vector != 0x2F || !w16_int2f(host.dos.os, context, regs)) {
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
    .file_commit = dos_os_file_commit,
    .path_delete = dos_os_path_delete,
    .path_rename = dos_os_path_rename,
    .path_attributes = dos_os_path_attributes,
    .dir_make = dos_os_dir_make,
    .dir_remove = dos_os_dir_remove,
    .dir_set = dos_os_dir_set,
    .dir_get = dos_os_dir_get,
    .drive_get = dos_os_drive_get,
    .drive_set = dos_os_drive_set,
    .drive_kind = dos_os_drive_kind,
    .volume_info = long_os_volume_info,
    .exact_space = long_os_exact_space,
    .drive_space = dos_os_drive_space,
    .find_first = dos_os_find_first,
    .find_next = dos_os_find_next,
    .find_close = dos_os_find_close,
    .memory = dos_os_memory,
    .local_time = dos_os_local_time,
    .time_set = dos_os_time_set,
    .machine_name = dos_os_machine_name,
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
    host.imports = &imports;
    host.icon_block = w16_icon_memory;
    host.loaded = &loaded;
    host.module32 = (uint32_t) (uintptr_t) GetModuleHandleA(NULL);
    /* The libraries the program imports are searched for through DOS's system, before dos_start. */
    host.dos.os = &w16_dos_os;
    host.dos.os_context = &handles;
    host.path = program_path();

    const char *strings = GetEnvironmentStrings();
    uint16_t stubs = make_stubs();
    w16_ne_error_t read = w16_ne_read((const uint8_t *) program.address, program.size, &ne);

    if (stubs == 0 || !make_entries() || read != W16NeOk ||
        w16_load_segments(&global, &ne, &loaded) != W16LoadOk || !w16_program_needs(&host) ||
        w16_load_bind(&global, &ne, &imports, &loaded) != W16LoadOk ||
        !w16_task_lay(&global, &ne, &loaded, tail, length, strings, strings_size(strings),
                      show_command(), &host.task)) {
        say_not_started(host.path, read);
        ExitProcess(W16_EXIT_NOT_LOADED);
    }
    host.module = loaded.module;
    /* DOS's state is the host's first member, so its callouts and the host's share one context. */
    dos_start(&vm, &host.dos, &w16_dos_os, &handles, host.task.psp);
    long_names_start(&long_names, &long_os, NULL);
    dos_protected(&host.dos, stubs);
    vm.callouts = &callouts;
    vm.callouts_context = &host;
    w16_task_entry(&host.task, &regs);

    GuestRegs start = regs;

    if (!w16_float_start(&host, &start)) {
        ExitProcess(W16_EXIT_NOT_LOADED);
    }
    /* The libraries the program needs start before it, on its stack. */
    if (!w16_library_begin(&host, NULL, &start)) {
        ExitProcess(W16_EXIT_NOT_LOADED);
    }
    if (!cpu_run(&vm, &regs)) {
        ExitProcess(W16_EXIT_NOT_RUN);
    }
    w16_finish(&host, &start);
}
