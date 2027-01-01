/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"
#include "system_sounds.h"

#include "file.h"
#include "file_path.h"
#include "handle_table.h"
#include "libk.h"
#include "load_set.h"
#include "physmap.h"
#include "process.h"
#include "process_env.h"
#include "process_spawn.h"
#include "registry.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "vm_host.h"
#include "volume.h"
#ifdef CONFIG_GUI
#include "user32.h"
#endif

/*
 * Removes its own 4 bytes of argument like every other Win32 entry point. It
 * returns only when DLLs have to hear the process end, and then not to its
 * caller: the thread leaves the gate for the detach loop instead.
 */
void WINAPI k32_ExitProcess(UINT uExitCode)
{
    process_exit(uExitCode);
}

/* The most of a program's last words that are shown, and what it exits with. */
#define FATAL_TEXT_SIZE 512U
#define FATAL_EXIT_CODE 0xFFFFFFFFU
#define SEM_NOGPFAULTERRORBOX 0x0002U

/*
 * PROVISIONAL: the program's text, or words of the system's own for NULL, in a
 * box titled "Program Error" whose one button is Close, unless the program
 * asked for no such boxes; then the program ends. A text that cannot be read
 * leaves the box without words. With no window system the text goes to the
 * log, on one line, since nothing of a program's may look like the kernel's.
 */
void WINAPI k32_FatalAppExitA(UINT uAction, const char *lpMessageText)
{
    char text[FATAL_TEXT_SIZE] = "This program cannot go on after an error, and will be closed.";

    (void) uAction;

    if (lpMessageText != NULL &&
        process_user_string(text, sizeof(text), lpMessageText) == UserAccessFault) {
        text[0] = '\0';
    }
    if ((process_error_mode() & SEM_NOGPFAULTERRORBOX) == 0) {
#ifdef CONFIG_GUI
        user32_fatal_box(text);
#else
        for (char *next = text; *next != '\0'; next++) {
            if ((uint8_t) *next < ' ') {
                *next = ' ';
            }
        }
        serial_write("APP_FATAL: ");
        serial_write_line(text);
#endif
    }

    process_exit(FATAL_EXIT_CODE);
}

/*
 * Frozen for the profile, so that CRT startup is deterministic. The value is
 * what Microsoft's own compatibility tooling used to make a system report
 * version 4.0, Windows 95; if a fixture ever needs another reserved-bit
 * pattern it gets a named profile rather than a quiet edit here.
 */
DWORD WINAPI k32_GetVersion(void)
{
    return 0xC0000004;
}

#define OSVERSIONINFOA_SIZE 148U
#define VERSION_FIELDS_OFFSET 4U
#define CSD_VERSION_OFFSET 20U
#define CSD_VERSION_SIZE 128U
#define VERSION_KEY "Software\\Microsoft\\Windows\\CurrentVersion"
#define VERSION_SUBVERSION "SubVersionNumber"

/*
 * What Windows 95 says of itself. A size other than an OSVERSIONINFOA's
 * answers FALSE with the last error left alone; then 4.0, build 0x04000457
 * (4.00.1111) and VER_PLATFORM_WIN32_WINDOWS; the CSD text is the registry's
 * SubVersionNumber read into its 128 bytes, the bytes past the value left as
 * they were, or 128 zeros when it cannot be read. A structure that cannot be
 * read or written answers FALSE with ERROR_NOACCESS, where Windows 95 faults.
 */
BOOL WINAPI k32_GetVersionExA(void *lpVersionInformation)
{
    static const DWORD fields[4] = {4, 0, 0x04000457, 1};
    uint8_t *structure = lpVersionInformation;
    Registry *registry = registry_machine();
    uint8_t csd[CSD_VERSION_SIZE];
    uint32_t csd_length = CSD_VERSION_SIZE;
    RegistryValueView value;
    uint32_t key;
    DWORD size;

    if (!process_copy_in(&size, structure, sizeof(size))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (size != OSVERSIONINFOA_SIZE) {
        return FALSE;
    }
    memset(csd, 0, sizeof(csd));
    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, VERSION_KEY, false, &key, NULL) ==
        RegistryOk) {
        if (registry_query(registry, key, VERSION_SUBVERSION, &value) == RegistryOk &&
            value.data_length <= CSD_VERSION_SIZE) {
            memcpy(csd, value.data, value.data_length);
            csd_length = value.data_length;
        }
        registry_close(registry, key);
    }
    if (!process_copy_out(structure + VERSION_FIELDS_OFFSET, fields, sizeof(fields)) ||
        !process_copy_out(structure + CSD_VERSION_OFFSET, csd, csd_length)) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * Reads the field and changes nothing. A GetLastError that cleared what it
 * returned would make the error readable exactly once, and a runtime that
 * checks it twice would see the second call succeed.
 *
 * KERNEL32's own code does this, SetLastError and GetCurrentThreadId without
 * the kernel (user_startup.S), so only a program that makes the call by its
 * number comes here.
 */
DWORD WINAPI k32_GetLastError(void)
{
    return thread_last_error();
}

/*
 * Any value is stored as given: Win32 lets a program keep its own codes there,
 * and FS:[0x0C] has to read back exactly what was set (ADR-013).
 */
void WINAPI k32_SetLastError(DWORD dwErrCode)
{
    thread_set_last_error(dwErrCode);
}

/*
 * The pseudo-handles Windows 95 hands out (Q53GAME pseudo): the same values in
 * every process and thread, meaning whoever asks. Closing one is TRUE and
 * does nothing.
 */
DWORD WINAPI k32_GetCurrentProcess(void)
{
    return K32_PSEUDO_PROCESS;
}

DWORD WINAPI k32_GetCurrentThread(void)
{
    return K32_PSEUDO_THREAD;
}

bool k32_inherit_requested(const void *attributes)
{
    SECURITY_ATTRIBUTES copy;

    return attributes != NULL && process_copy_in(&copy, attributes, sizeof(copy)) &&
           copy.bInheritHandle != FALSE;
}

/* The process a value names: the caller for the pseudo-handle, or a handle's process. */
static Win32Process *named_process(DWORD handle)
{
    if (handle == K32_PSEUDO_PROCESS) {
        return process_current();
    }

    return handle_table_find_process(process_handles(), handle);
}

/* A running process's table, which another may copy handles into and out of. */
static ProcessHandles *live_table(DWORD process_handle)
{
    Win32Process *process = named_process(process_handle);

    return process != NULL && process_running(process) ? process_handles_of(process) : NULL;
}

/*
 * Between any two running processes the caller has handles to, its own
 * included. A pseudo-handle gives a real handle to the caller's own process
 * or thread (Q53GAME dup), and only when the caller is the source
 * (PROVISIONAL: another process's pseudo-handles were not measured). A value
 * that names nothing, or a process that has ended, is error 6. The copy is
 * inheritable when bInheritHandle says so. Its access is dwDesiredAccess
 * unless DUPLICATE_SAME_ACCESS keeps the source's, and a file's calls hold
 * it to that (Q70FIO dup_read: a read-only copy of a file open to write is
 * refused a write, 5). DUPLICATE_CLOSE_SOURCE closes the source in its own
 * table as CloseHandle would, a file's close setting error 0
 * (dup_close_src).
 */
BOOL WINAPI k32_DuplicateHandle(DWORD hSourceProcessHandle, DWORD hSourceHandle,
                                DWORD hTargetProcessHandle, DWORD *lpTargetHandle,
                                DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwOptions)
{
    ProcessHandles *source = live_table(hSourceProcessHandle);
    ProcessHandles *target = live_table(hTargetProcessHandle);
    uint32_t copy = WIN32_HANDLE_NONE;

    if (source == NULL || target == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (hSourceHandle == K32_PSEUDO_PROCESS && source == process_handles()) {
        copy = handle_table_add(target, Win32HandleProcess, process_current());
        if (copy != WIN32_HANDLE_NONE) {
            process_hold(process_current());
        }
    } else if (hSourceHandle == K32_PSEUDO_THREAD && source == process_handles()) {
        Thread *thread = thread_current();

        copy = handle_table_add(target, Win32HandleThread, thread);
        if (copy != WIN32_HANDLE_NONE) {
            thread->handle_refs++;
        }
    } else {
        copy = handle_table_copy(source, hSourceHandle, target, false);
    }

    if (copy == WIN32_HANDLE_NONE) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    handle_table_set_inheritable(target, copy, bInheritHandle != FALSE);
    if ((dwOptions & DUPLICATE_SAME_ACCESS) == 0) {
        handle_table_narrow(target, copy, dwDesiredAccess);
    }
    if (lpTargetHandle != NULL && !process_copy_out(lpTargetHandle, &copy, sizeof(copy))) {
        handle_table_close(target, copy);
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if ((dwOptions & DUPLICATE_CLOSE_SOURCE) != 0) {
        const Win32HandleEntry *closed = handle_table_find(source, hSourceHandle);
        bool sets_error = closed != NULL &&
                          (closed->type == Win32HandleFile || closed->type == Win32HandleMapping);

        /* Q70FIO dup_close_src: closed as CloseHandle closes it, error 0 for a file. */
        if (handle_table_close(source, hSourceHandle) && sets_error) {
            thread_set_last_error(ERROR_SUCCESS);
        }
    }

    return TRUE;
}

/* The C runtime's handle table is as large as it asks, up to 256 (Q53GAME). */
UINT WINAPI k32_SetHandleCount(UINT uNumber)
{
    return uNumber < K32_HANDLE_COUNT_MAX ? uNumber : K32_HANDLE_COUNT_MAX;
}

UINT WINAPI k32_SetErrorMode(UINT uMode)
{
    return process_swap_error_mode(uMode);
}

DWORD WINAPI k32_SetUnhandledExceptionFilter(DWORD lpTopLevelExceptionFilter)
{
    return process_swap_exception_filter(lpTopLevelExceptionFilter);
}

/*
 * There is no debugger to hear it. Windows 95 leaves the last error alone
 * (Q53GAME dbgstr), and so does this.
 */
void WINAPI k32_OutputDebugStringA(const char *lpOutputString)
{
    (void) lpOutputString;
}

/*
 * Windows 95 ignores both arguments and plays the default sound (PROVISIONAL:
 * unmeasured), here through MMTASK.EXE (ADR-390); with no helper, nothing.
 */
BOOL WINAPI k32_Beep(DWORD dwFreq, DWORD dwDuration)
{
    (void) dwFreq;
    (void) dwDuration;
    (void) system_sound_request(SYSTEM_SOUND_BEEP);

    return TRUE;
}

static BOOL refuse(DWORD error)
{
    thread_set_last_error(error);

    return FALSE;
}

/* What CreateProcessA has read of its arguments before anything starts. */
typedef struct
{
    char name[FILE_PATH_MAX];
    char command_line[PROCESS_COMMAND_LINE_SIZE];
    STARTUPINFOA startup;
    char title[PROCESS_TITLE_SIZE];
    char environment[PROCESS_ENVIRONMENT_SIZE];
    uint32_t environment_size;
    char directory[FILE_PATH_MAX];
} SpawnArguments;

/* Where a block's entries end: past the empty entry, or 0 when none fits the size. */
static uint32_t block_size(const char *block, uint32_t size)
{
    for (uint32_t at = 0; at + 1 < size; at++) {
        if (block[at] == '\0' && (at == 0 || block[at + 1] == '\0')) {
            return at == 0 ? 1 : at + 2;
        }
    }

    return 0;
}

/*
 * The child's environment: the block the parent named, or else the parent's
 * own as it stands, with whatever SetEnvironmentVariableA made of it (Q54PROC
 * env_block, env_inherited). One with no end inside what a block can hold
 * here is refused (PROVISIONAL).
 */
static DWORD read_environment(const void *environment, SpawnArguments *arguments)
{
    const char *from = environment != NULL ? environment : process_env_block();
    uint32_t size = sizeof(arguments->environment);

    memset(arguments->environment, 0, size);
    for (uint32_t at = 0; at < size; at++) {
        if (!process_copy_in(&arguments->environment[at], &from[at], 1)) {
            break;
        }
        if (at > 0 && arguments->environment[at] == '\0' &&
            arguments->environment[at - 1] == '\0') {
            break;
        }
    }

    arguments->environment_size = block_size(arguments->environment, size);

    return arguments->environment_size != 0 ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/*
 * The child's current directory has to be one there is: a directory of a
 * drive a server offers (ADR-179), or the root of C: (ADR-156). Any other is
 * refused with the error NT gives (PROVISIONAL: Windows 95's was not
 * measured). It is kept resolved, without a trailing '\\'.
 */
/* A directory named by the kernel's own copy of its name, resolved and checked. */
static DWORD take_directory(const char *name, SpawnArguments *arguments)
{
    int32_t part;
    uint32_t attributes = 0;

    if (process_path_full(name, arguments->directory, &part) != FilePathOk) {
        return ERROR_DIRECTORY;
    }

    size_t length = strlen(arguments->directory);

    if (length > 3 && arguments->directory[length - 1] == '\\') {
        arguments->directory[length - 1] = '\0';
    }
    if (volume_exists((uint8_t) arguments->directory[0])) {
        return kernel32_served_attributes(arguments->directory, &attributes) == ERROR_SUCCESS &&
                       (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0
                   ? ERROR_SUCCESS
                   : ERROR_DIRECTORY;
    }

    return libk_strcasecmp(arguments->directory, PROCESS_FIRST_DIRECTORY) == 0 ? ERROR_SUCCESS
                                                                               : ERROR_DIRECTORY;
}

static DWORD read_directory(const char *directory, SpawnArguments *arguments)
{
    char name[FILE_PATH_MAX];

    arguments->directory[0] = '\0';
    if (directory == NULL) {
        return ERROR_SUCCESS;
    }
    if (process_user_string(name, sizeof(name), directory) != UserAccessOk) {
        return ERROR_DIRECTORY;
    }

    return take_directory(name, arguments);
}

/*
 * The application name, or none when the command line is to name the program
 * (locate_in_line), and the command line, which is the application name when
 * there is none. A name the program cannot be read from is a name of nothing
 * (PROVISIONAL), and a command line longer than the parameters' page keeps
 * one is refused as a parameter (PROVISIONAL: Q63PROC's 1,000 characters
 * started).
 */
static DWORD read_names(const char *application, const char *command_line,
                        SpawnArguments *arguments)
{
    const char *line = command_line != NULL ? command_line : application;

    switch (process_user_string(arguments->command_line, sizeof(arguments->command_line), line)) {
    case UserAccessOk:
        break;
    case UserAccessTooLong:
        return ERROR_INVALID_PARAMETER;
    default:
        return ERROR_NOACCESS;
    }

    arguments->name[0] = '\0';

    return application == NULL || process_user_string(arguments->name, sizeof(arguments->name),
                                                      application) == UserAccessOk
               ? ERROR_SUCCESS
               : ERROR_FILE_NOT_FOUND;
}

/* A name with no directory and no drive in it. */
static bool is_bare_name(const char *name)
{
    for (; *name != '\0'; name++) {
        if (*name == '\\' || *name == '/' || *name == ':') {
            return false;
        }
    }

    return true;
}

/*
 * A program is one of the boot's modules, found by a path in the root of C:
 * (ADR-156): the name resolved against the current directory, or a bare
 * name, which Windows 95 looks for in the directory its caller's program
 * came from too, the root of C: for every module (PROVISIONAL: the rest of
 * its search is not modelled). Anything else is not there: 2, below a
 * directory that is not there too, as WinExec's nodir case measured
 * (Q54PROC).
 */
static const BootObject *find_program(const char *name)
{
    char full[FILE_PATH_MAX];
    int32_t part;

    if (process_path_full(name, full, &part) != FilePathOk) {
        return NULL;
    }

    const char *root_name = file_path_root_name(full);

    if (root_name != NULL) {
        return process_spawn_find_program(root_name);
    }

    return is_bare_name(name) ? process_spawn_find_program(name) : NULL;
}

/* Why a program is not found: 161 for a name that no file can have (Q138ODD), else 2. */
static DWORD program_error(const char *name)
{
    char full[FILE_PATH_MAX];
    int32_t part;

    return process_path_full(name, full, &part) == FilePathBad ? ERROR_BAD_PATHNAME
                                                               : ERROR_FILE_NOT_FOUND;
}

const BootObject *k32_program_named(const char *name)
{
    return find_program(name);
}

static DWORD spawn_error(process_spawn_error_t error, pe_error_t load_error)
{
    switch (error) {
    case ProcessSpawnNotFound:
        return ERROR_FILE_NOT_FOUND;
    case ProcessSpawnLoadFailed:
        return k32_load_error(load_error);
    case ProcessSpawnBadName:
        return ERROR_INVALID_PARAMETER;
    case ProcessSpawnPoolFull:
    case ProcessSpawnNoMemory:
    default:
        return ERROR_NOT_ENOUGH_MEMORY;
    }
}

/*
 * Where a program is: a file a drive holds, by its full path, or one of the
 * boot's modules; and whether App Paths named it, or a longer piece of its
 * command line than the first word (locate_in_line).
 */
typedef struct
{
    char path[FILE_PATH_MAX];
    const BootObject *program;
    bool by_app_paths;
    bool by_piece;
} Located;

bool k32_file_on_drive(const char *full)
{
    uint32_t attributes = 0;

    return volume_exists((uint8_t) full[0]) &&
           kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static void copy_path(char *out, const char *full)
{
    size_t length = strlen(full);

    memcpy(out, full, length + 1);
}

/*
 * A file a drive holds wins over the boot's modules, which answer only where
 * no drive does (ADR-200, ADR-168). A name with a path names the file there,
 * made full against the current directory (Q54PROC relative). A bare
 * application name is looked for in the current directory alone (Q73LOAD
 * app); any other bare name where SearchPathA looks, the caller's program's
 * directory first (Q73LOAD cmd, winexec).
 */
static bool locate(const char *name, bool application, Located *out)
{
    char full[FILE_PATH_MAX];
    int32_t part;

    out->path[0] = '\0';
    out->program = NULL;
    out->by_piece = false;

    if (!is_bare_name(name) || application) {
        if (process_path_full(name, full, &part) == FilePathOk && k32_file_on_drive(full)) {
            copy_path(out->path, full);
            return true;
        }
    } else {
        char path[FILE_PATH_MAX];
        bool has_path = kernel32_environment_value("PATH", path, sizeof(path));

        if (kernel32_search(process_env_module_path(process_env()), process_current_directory(),
                            has_path ? path : NULL, name, full)) {
            copy_path(out->path, full);
            return true;
        }
    }

    out->program = find_program(name);

    return out->program != NULL;
}

/* A variable of the child's environment block, its name matched whatever its case. */
static bool child_variable(const SpawnArguments *arguments, const char *name, char *out,
                           size_t out_size)
{
    size_t name_length = strlen(name);
    const char *entry = arguments->environment;
    const char *end = arguments->environment + arguments->environment_size;

    while (entry < end && *entry != '\0') {
        size_t length = strlen(entry);
        bool same = length > name_length && entry[name_length] == '=';

        for (size_t i = 0; same && i < name_length; i++) {
            char c = entry[i] >= 'a' && entry[i] <= 'z' ? (char) (entry[i] - 'a' + 'A') : entry[i];

            same = c == name[i];
        }
        if (same && length - name_length - 1U < out_size) {
            memcpy(out, entry + name_length + 1U, length - name_length);
            return true;
        }
        entry += length + 1U;
    }

    return false;
}

static bool set_library(const void *context, const char *canonical, PhysRange *file_out)
{
    return load_set_find(context, canonical, file_out);
}

static const char *set_path_of(const void *context, const char *canonical)
{
    return load_set_path_of(context, canonical);
}

static const char *set_short_of(const void *context, const char *canonical)
{
    return load_set_short_path_of(context, canonical);
}

static struct FileObject *set_take_hold(const void *context, const char *canonical)
{
    return load_set_take_hold((LoadSet *) context, canonical);
}

void k32_drive_files_of(LoadSet *set, PhysRange program, const char *path,
                        ProcessDriveFiles *drive_out)
{
    drive_out->program = program;
    drive_out->path = path;
    drive_out->library = set_library;
    drive_out->path_of = set_path_of;
    drive_out->short_of = set_short_of;
    drive_out->take_hold = set_take_hold;
    drive_out->context = set;
}

/*
 * A VM host, found where Windows 95's own programs are, C:\WINDOWS\SYSTEM,
 * before the boot's modules (ADR-200): read with its DLLs into a load set of
 * its own, which *host_set_out names, or else the catalog's module. With
 * neither, the program it would run is no program, as before.
 */
static DWORD find_host(const char *name, LoadSet **host_set_out, ProcessDriveFiles *drive,
                       const BootObject **module_out)
{
    char path[FILE_PATH_MAX];
    size_t directory = sizeof(K32_SYSTEM_DIRECTORY) - 1U;
    size_t length = strlen(name);
    void *room;

    *host_set_out = NULL;
    *module_out = NULL;
    if (directory + 1U + length < sizeof(path)) {
        memcpy(path, K32_SYSTEM_DIRECTORY, directory);
        path[directory] = '\\';
        memcpy(path + directory + 1U, name, length + 1U);
    }
    if (directory + 1U + length >= sizeof(path) || !k32_file_on_drive(path)) {
        *module_out = process_spawn_find_program(name);
        return *module_out != NULL ? ERROR_SUCCESS : ERROR_BAD_EXE_FORMAT;
    }

    DWORD error = load_set_begin(host_set_out, 0, &room);

    if (error != ERROR_SUCCESS) {
        *host_set_out = NULL;
        return error;
    }
    error = load_set_program(*host_set_out, path);
    if (error == ERROR_SUCCESS) {
        LoadPlaces places = {path, process_current_directory(), NULL, NULL};

        error = load_set_imports(*host_set_out, &places);
    }
    if (error != ERROR_SUCCESS) {
        load_set_end(*host_set_out);
        *host_set_out = NULL;
        return error;
    }
    k32_drive_files_of(*host_set_out, (*host_set_out)->files[0].bytes,
                       (*host_set_out)->files[0].path, drive);

    return ERROR_SUCCESS;
}

/*
 * How long a 16-bit Windows program's command tail may be when 32-bit code
 * starts it: what the Win16 host keeps of one (COMMAND_TAIL_MAX, the PSP's
 * room). W3's WinExec of a 16-bit program answered 0 with 167 characters and
 * started it with 70; where between Windows 95 draws the line is
 * PROVISIONAL.
 */
#define NE_TAIL_MOST 126U

static bool tail_blank(char c)
{
    return c == ' ' || c == '\t';
}

/* What follows the program's name on @p line, as the hosts split it (command.c). */
static uint32_t tail_length(const char *line)
{
    const char *at = line;

    while (tail_blank(*at)) {
        at++;
    }
    if (*at == '"') {
        at++;
        while (*at != '\0' && *at != '"') {
            at++;
        }
        if (*at == '"') {
            at++;
        }
    } else {
        while (*at != '\0' && !tail_blank(*at)) {
            at++;
        }
    }

    return (uint32_t) strlen(at);
}

static bool line_program_there(SpawnArguments *arguments, Located *out)
{
    if (file_path_program(arguments->command_line, arguments->name) != FilePathOk) {
        return false;
    }

    return locate(arguments->name, false, out);
}

static size_t past_blanks(const char *line, size_t at)
{
    while (tail_blank(line[at])) {
        at++;
    }

    return at;
}

static size_t next_beginning_end(const char *line, size_t at)
{
    size_t end = past_blanks(line, at);

    while (line[end] != '\0' && !tail_blank(line[end])) {
        end++;
    }

    return end;
}

/*
 * The program a line names without quotes: its first word, or else the
 * shortest longer beginning, up to a blank, that names one. That one is put in
 * quotes, which the child sees, so C:\Program Files\A.EXE needs none (Q63PROC,
 * unquoted; the rest PROVISIONAL).
 */
static bool locate_in_line(SpawnArguments *arguments, Located *out)
{
    if (line_program_there(arguments, out)) {
        return true;
    }

    char *line = arguments->command_line;
    size_t length = strlen(line);

    if (length + 2U >= sizeof(arguments->command_line)) {
        return false;
    }

    /* With the opening quote in place, a closing one put over the character after a beginning
       is enough to have it read as one path, so no copy of the line is needed. */
    memmove(&line[1], line, length + 1U);
    line[0] = '"';

    /* For the whole line the closing quote covers the terminator, so a second one must follow. */
    line[length + 2U] = '\0';

    /* The first look has dealt with the shortest beginning, so the search starts at its end. */
    size_t end = next_beginning_end(line, 1U);

    while (line[end] != '\0') {
        end = next_beginning_end(line, end);

        char after = line[end];

        line[end] = '"';
        if (line_program_there(arguments, out)) {
            memmove(&line[end + 2U], &line[end + 1U], length + 1U - end);
            line[end + 1U] = after;
            out->by_piece = true;

            return true;
        }
        line[end] = after;
    }

    return false;
}

/* Where Windows 95 keeps the programs a shell starts by name alone. */
#define APP_PATHS "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\"

/* A REG_SZ value of @p program's App Paths key: its default when @p name is NULL, or false. */
static bool app_paths_value(const char *program, const char *name, char *out, size_t size)
{
    Registry *registry = registry_machine();
    char path[FILE_PATH_MAX];
    size_t prefix = strlen(APP_PATHS);
    size_t length = strlen(program);
    uint32_t key;
    RegistryValueView value;
    bool found = false;

    if (prefix + length + 1U > sizeof(path)) {
        return false;
    }
    memcpy(path, APP_PATHS, prefix);
    memcpy(path + prefix, program, length + 1U);
    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, path, false, &key, NULL) != RegistryOk) {
        return false;
    }
    if (registry_query(registry, key, name, &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ && value.data_length > 1 && value.data_length <= size) {
        memcpy(out, value.data, value.data_length);
        out[value.data_length - 1] = '\0';
        found = true;
    }
    registry_close(registry, key);

    return found;
}

/*
 * The child's PATH with App Paths' Path for @p program before it, as Windows
 * 95's shell starts a program App Paths names (PROVISIONAL): its other
 * variables kept in their order, PATH made when it has none. A block that
 * would overflow is left as it was.
 */
static void put_app_path(SpawnArguments *arguments, const char *program)
{
    static char block[PROCESS_ENVIRONMENT_SIZE];
    static char old[PROCESS_ENVIRONMENT_SIZE];
    char extra[FILE_PATH_MAX];
    const char *entry = arguments->environment;
    const char *end = arguments->environment + arguments->environment_size;
    uint32_t at = 0;
    bool had_path = child_variable(arguments, "PATH", old, sizeof(old));

    if (!app_paths_value(program, "Path", extra, sizeof(extra))) {
        return;
    }

    size_t extra_length = strlen(extra);
    bool separated = extra_length != 0 && extra[extra_length - 1U] == ';';
    size_t needed = 5U + extra_length + (separated ? 0U : 1U) + (had_path ? strlen(old) : 0U) + 1U;

    if (needed + 1U > sizeof(block)) {
        return;
    }
    memcpy(block, "PATH=", 5);
    memcpy(block + 5, extra, extra_length);
    at = 5U + (uint32_t) extra_length;
    if (!separated && had_path) {
        block[at++] = ';';
    }
    if (had_path) {
        memcpy(block + at, old, strlen(old));
        at += (uint32_t) strlen(old);
    }
    block[at++] = '\0';
    while (entry < end && *entry != '\0') {
        size_t length = strlen(entry);
        bool path_entry = length > 4U && entry[4] == '=' && (entry[0] | 0x20) == 'p' &&
                          (entry[1] | 0x20) == 'a' && (entry[2] | 0x20) == 't' &&
                          (entry[3] | 0x20) == 'h';

        if (!path_entry) {
            if (at + length + 2U > sizeof(block)) {
                return;
            }
            memcpy(block + at, entry, length + 1U);
            at += (uint32_t) length + 1U;
        }
        entry += length + 1U;
    }
    block[at++] = '\0';
    memcpy(arguments->environment, block, at);
    arguments->environment_size = at;
}

/*
 * The child of what has been read, and the caller's two handles to it. A
 * program a drive holds is read first, with every DLL its imports reach that
 * a drive holds, searched for in the child's own places (ADR-200); the child
 * takes the files' holds the moment it is made. A DOS or 16-bit Windows
 * program, from a drive or the boot's modules, starts its VM host instead,
 * which finds the program in its arena (ADR-269). The child runs from here
 * on: one with no handle to it could never be ended, so a table too full for
 * them ends it there.
 */
static DWORD start_child(const SpawnArguments *arguments, const Located *located, LoadSet *set,
                         bool inherit, DWORD flags, PROCESS_INFORMATION *information)
{
    ProcessDriveFiles drive;
    ProcessForeign foreign;
    const BootObject *program = located->program;
    LoadSet *host_set = NULL;
    bool hosted = false;
    char catalog_path[FILE_PATH_MAX];

    if (located->program != NULL) {
        hosted = process_spawn_foreign_kind(located->program, &foreign.kind) &&
                 process_spawn_program_path(located->program, catalog_path, sizeof(catalog_path));
        foreign.bytes = located->program->bytes;
        foreign.path = catalog_path;
        foreign.on_drive = false;
    } else {
        char path_list[FILE_PATH_MAX];
        DWORD error = load_set_program(set, located->path);

        hosted = error == ERROR_SUCCESS && vm_host_name(set->files[0].kind) != NULL;
        if (hosted) {
            foreign.kind = set->files[0].kind;
            foreign.bytes = set->files[0].bytes;
            foreign.path = set->files[0].path;
            foreign.on_drive = true;
        } else if (error == ERROR_SUCCESS) {
            LoadPlaces places = {
                located->path,
                arguments->directory[0] != '\0' ? arguments->directory
                                                : process_current_directory(),
                child_variable(arguments, "PATH", path_list, sizeof(path_list)) ? path_list : NULL,
                NULL};

            error = load_set_imports(set, &places);
        }
        if (error != ERROR_SUCCESS) {
            return error;
        }
        /* Q73NAME: the program is named by its full path, every name long, in capitals. */
        if (!hosted) {
            k32_drive_files_of(set, set->files[0].bytes, set->files[0].path, &drive);
        }
    }
    /*
     * A 16-bit Windows program 32-bit code starts with a tail longer than its
     * host keeps is refused, as W3 saw Windows 95's WinExec refuse one; a
     * 16-bit caller's start, never measured, still cuts it (PROVISIONAL).
     */
    if (hosted && foreign.kind == PeFileNe &&
        process_vm_host_program(process_current())->kind == PeFileOther &&
        tail_length(arguments->command_line) > NE_TAIL_MOST) {
        return ERROR_INVALID_PARAMETER;
    }
    if (hosted) {
        DWORD error = find_host(vm_host_name(foreign.kind), &host_set, &drive, &program);

        if (error != ERROR_SUCCESS) {
            return error;
        }
    }

    ProcessChildRequest request = {program,
                                   program == NULL ? &drive : NULL,
                                   arguments->command_line,
                                   process_error_mode(),
                                   &arguments->startup,
                                   arguments->startup.lpTitle != NULL ? arguments->title : NULL,
                                   arguments->environment,
                                   arguments->environment_size,
                                   inherit ? process_handles() : NULL,
                                   (flags & CREATE_SUSPENDED) != 0,
                                   flags & (CREATE_NEW_CONSOLE | DETACHED_PROCESS),
                                   arguments->directory[0] != '\0' ? arguments->directory : NULL,
                                   hosted ? &foreign : NULL};
    Win32Process *child;
    pe_error_t load_error = PeOk;
    process_spawn_error_t spawned = process_spawn_child(&request, &child, &load_error);

    if (spawned != ProcessSpawnOk) {
        if (host_set != NULL) {
            load_set_end(host_set);
        }
        return spawn_error(spawned, load_error);
    }
    /*
     * A host read from a drive is held as any program is. Windows 95 holds no
     * DOS program's file, even while it runs, and holds a 16-bit task's as a
     * 32-bit program's (W2 Q102RUNF).
     */
    if (host_set != NULL) {
        load_set_give(host_set, child);
        load_set_end(host_set);
    }
    if (!hosted || foreign.kind == PeFileNe) {
        load_set_give(set, child);
    }

    Thread *primary = process_primary_thread(child);
    ProcessHandles *handles = process_handles();

    memset(information, 0, sizeof(*information));
    information->hProcess = handle_table_add(handles, Win32HandleProcess, child);
    if (information->hProcess == WIN32_HANDLE_NONE) {
        process_terminate(child, PROCESS_ABNORMAL_EXIT_CODE);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    process_hold(child);

    information->hThread = handle_table_add(handles, Win32HandleThread, primary);
    if (information->hThread == WIN32_HANDLE_NONE) {
        handle_table_close(handles, information->hProcess);
        process_terminate(child, PROCESS_ABNORMAL_EXIT_CODE);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    primary->handle_refs++;
    primary->reclaimable = true;
    information->dwProcessId = process_id(child);
    information->dwThreadId = primary->tid;
#ifdef CONFIG_GUI
    process_spawn_child_view(child, &arguments->startup);
#endif

    return ERROR_SUCCESS;
}

/*
 * locate_in_line's program started. When one that a longer piece names fails,
 * the error is the first try's, as Windows 95 keeps it: nothing was there.
 */
static DWORD start_in_line(const SpawnArguments *arguments, const Located *located, LoadSet *set,
                           bool inherit, DWORD flags, PROCESS_INFORMATION *information)
{
    DWORD error = start_child(arguments, located, set, inherit, flags, information);

    return error != ERROR_SUCCESS && located->by_piece ? ERROR_FILE_NOT_FOUND : error;
}

const uint8_t *k32_program_file(const char *name, LoadSet **set_out, uint32_t *size_out)
{
    Located located;
    void *room;

    *set_out = NULL;
    *size_out = 0;
    if (!locate(name, false, &located) || located.program != NULL ||
        load_set_begin(set_out, 0, &room) != ERROR_SUCCESS) {
        return NULL;
    }
    if (load_set_file(*set_out, located.path) != ERROR_SUCCESS) {
        load_set_end(*set_out);
        *set_out = NULL;
        return NULL;
    }
    *size_out = (*set_out)->files[0].bytes.size;

    return phys_to_virt((*set_out)->files[0].bytes.base);
}

/* A start's own room, in its load set's frames: given back by load_set_end on every way out. */
static DWORD begin_start(LoadSet **set_out, SpawnArguments **arguments_out)
{
    void *room = NULL;
    DWORD error = load_set_begin(set_out, sizeof(SpawnArguments), &room);

    *arguments_out = room;

    return error;
}

static BOOL create_process(SpawnArguments *arguments, LoadSet *set, const char *lpApplicationName,
                           char *lpCommandLine, void *lpProcessAttributes, void *lpThreadAttributes,
                           BOOL bInheritHandles, DWORD dwCreationFlags, void *lpEnvironment,
                           const char *lpCurrentDirectory, void *lpStartupInfo,
                           void *lpProcessInformation)
{
    PROCESS_INFORMATION information;
    Located located;
    DWORD error = read_names(lpApplicationName, lpCommandLine, arguments);

    if (error != ERROR_SUCCESS) {
        return refuse(error);
    }

    /* A program that is not there is 2 whatever else came with it. */
    if (lpApplicationName != NULL ? !locate(arguments->name, true, &located)
                                  : !locate_in_line(arguments, &located)) {
        return refuse(program_error(arguments->name));
    }

    memset(&arguments->startup, 0, sizeof(arguments->startup));
    if (lpStartupInfo != NULL &&
        !process_copy_in(&arguments->startup, lpStartupInfo, sizeof(arguments->startup))) {
        return refuse(ERROR_NOACCESS);
    }
    if (arguments->startup.lpTitle != NULL &&
        process_user_string(arguments->title, sizeof(arguments->title),
                            arguments->startup.lpTitle) != UserAccessOk) {
        return refuse(ERROR_INVALID_PARAMETER);
    }
    if (!process_user_writable(lpProcessInformation, sizeof(information))) {
        return refuse(ERROR_NOACCESS);
    }

    error = read_directory(lpCurrentDirectory, arguments);
    if (error == ERROR_SUCCESS) {
        error = read_environment(lpEnvironment, arguments);
    }
    if (error != ERROR_SUCCESS) {
        return refuse(error);
    }

    /* A child cannot both have a console of its own and none (PROVISIONAL: NT's 87). */
    if ((dwCreationFlags & (CREATE_NEW_CONSOLE | DETACHED_PROCESS)) ==
        (CREATE_NEW_CONSOLE | DETACHED_PROCESS)) {
        return refuse(ERROR_INVALID_PARAMETER);
    }

    error = start_in_line(arguments, &located, set, bInheritHandles != FALSE, dwCreationFlags,
                          &information);
    if (error != ERROR_SUCCESS) {
        return refuse(error);
    }

    ProcessHandles *handles = process_handles();

    handle_table_set_inheritable(handles, information.hProcess,
                                 k32_inherit_requested(lpProcessAttributes));
    handle_table_set_inheritable(handles, information.hThread,
                                 k32_inherit_requested(lpThreadAttributes));

    /* Checked writable before the child existed, and nothing has run since. */
    process_copy_out(lpProcessInformation, &information, sizeof(information));

    if (!bInheritHandles || (arguments->startup.dwFlags & STARTF_USESTDHANDLES) == 0) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
    }

    return TRUE;
}

/*
 * Q54PROC's answers: a program that is not there is 2, a file that is no
 * program 193, and no names at all 87. A child that starts leaves the last
 * error alone when its parent hands it standard handles and lets it inherit,
 * and sets 6 when neither (cmdonly, relative; PROVISIONAL: which of the two
 * decides was not measured). The ids go to whoever asked, with a handle to
 * the child and one to its thread.
 */
BOOL WINAPI k32_CreateProcessA(const char *lpApplicationName, char *lpCommandLine,
                               void *lpProcessAttributes, void *lpThreadAttributes,
                               BOOL bInheritHandles, DWORD dwCreationFlags, void *lpEnvironment,
                               const char *lpCurrentDirectory, void *lpStartupInfo,
                               void *lpProcessInformation)
{
    SpawnArguments *arguments;
    LoadSet *set;

    if (lpApplicationName == NULL && lpCommandLine == NULL) {
        return refuse(ERROR_INVALID_PARAMETER);
    }
    if (begin_start(&set, &arguments) != ERROR_SUCCESS) {
        return refuse(ERROR_NOT_ENOUGH_MEMORY);
    }

    BOOL answer =
        create_process(arguments, set, lpApplicationName, lpCommandLine, lpProcessAttributes,
                       lpThreadAttributes, bInheritHandles, dwCreationFlags, lpEnvironment,
                       lpCurrentDirectory, lpStartupInfo, lpProcessInformation);

    load_set_end(set);

    return answer;
}

/*
 * The program the command line names, started as CreateProcessA starts one,
 * with uCmdShow for its window and nothing inherited (PROVISIONAL: WinExec's
 * child's STARTUPINFOA was not measured), and no handle kept to it. Q54PROC
 * winexec: a start answers above 31, here 33 (PROVISIONAL), with the last
 * error 0; a program not there answers 2, below a missing directory too, and
 * a file that is no program 0, each with its error as the last error.
 */
UINT WINAPI k32_WinExec(const char *lpCmdLine, UINT uCmdShow)
{
    PROCESS_INFORMATION information;
    SpawnArguments *arguments;
    LoadSet *set;
    Located located;

    if (lpCmdLine == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (begin_start(&set, &arguments) != ERROR_SUCCESS) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    DWORD error = read_names(NULL, lpCmdLine, arguments);

    if (error == ERROR_SUCCESS && !locate_in_line(arguments, &located)) {
        error = program_error(arguments->name);
    }
    if (error == ERROR_SUCCESS) {
        memset(&arguments->startup, 0, sizeof(arguments->startup));
        arguments->startup.cb = sizeof(arguments->startup);
        arguments->startup.dwFlags = STARTF_USESHOWWINDOW;
        arguments->startup.wShowWindow = (WORD) uCmdShow;
        error = read_environment(NULL, arguments);
    }
    if (error == ERROR_SUCCESS) {
        error = start_in_line(arguments, &located, set, false, 0, &information);
    }
    load_set_end(set);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? (UINT) error : 0;
    }

    handle_table_close(process_handles(), information.hThread);
    handle_table_close(process_handles(), information.hProcess);
    thread_set_last_error(ERROR_SUCCESS);

    return WINEXEC_STARTED;
}

/* LOADPARMS32: the environment, the counted command line, the show command. */
typedef struct
{
    uint32_t environment;
    uint32_t command_line;
    uint32_t show;
    uint32_t reserved;
} LoadParameters;

/* What LOADPARMS32's show points at: 2, then the window's show command. */
#define LOAD_SHOW_WORDS 2U
#define LOAD_SHOW_NORMAL 1U

/* A counted string's longest text: its count is one byte. */
#define LOAD_LINE_MAX 255U

/*
 * The child's command line: the module's name, then the parameters'
 * counted text up to the carriage return LoadModule's callers end it with.
 */
static DWORD read_load_line(uint32_t counted, SpawnArguments *arguments)
{
    char text[LOAD_LINE_MAX];
    uint32_t name_length = (uint32_t) strlen(arguments->name);
    uint8_t length = 0;
    uint32_t used = 0;

    memcpy(arguments->command_line, arguments->name, name_length + 1U);
    if (counted == 0) {
        return ERROR_SUCCESS;
    }
    if (!process_copy_in(&length, (const void *) (uintptr_t) counted, 1) ||
        !process_copy_in(text, (const uint8_t *) (uintptr_t) counted + 1, length)) {
        return ERROR_NOACCESS;
    }
    while (used < length && text[used] != '\r' && text[used] != '\0') {
        used++;
    }
    if (used == 0) {
        return ERROR_SUCCESS;
    }
    if (name_length + 1U + used + 1U > sizeof(arguments->command_line)) {
        return ERROR_INVALID_PARAMETER;
    }
    arguments->command_line[name_length] = ' ';
    memcpy(&arguments->command_line[name_length + 1U], text, used);
    arguments->command_line[name_length + 1U + used] = '\0';

    return ERROR_SUCCESS;
}

/*
 * A program started as WinExec starts one, from its module's name and a
 * LOADPARMS32: its environment (the caller's when there is none), its
 * counted command line after the name, its show command from the second
 * of the two words the block points at. It answers as WinExec does here,
 * 33 for a start (PROVISIONAL: Windows 95's WinExec answered 10375 in
 * Q63PROC, and its LoadModule is unmeasured).
 */
DWORD WINAPI k32_LoadModule(const char *lpModuleName, const void *lpParameterBlock)
{
    LoadParameters parameters = {0};
    WORD show[LOAD_SHOW_WORDS] = {0, LOAD_SHOW_NORMAL};
    PROCESS_INFORMATION information;
    SpawnArguments *arguments;
    LoadSet *set;
    Located located;

    if (lpModuleName == NULL ||
        (lpParameterBlock != NULL &&
         !process_copy_in(&parameters, lpParameterBlock, sizeof(parameters)))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (begin_start(&set, &arguments) != ERROR_SUCCESS) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    DWORD error =
        process_user_string(arguments->name, sizeof(arguments->name), lpModuleName) == UserAccessOk
            ? ERROR_SUCCESS
            : ERROR_FILE_NOT_FOUND;

    if (error == ERROR_SUCCESS) {
        error = read_load_line(parameters.command_line, arguments);
    }
    if (error == ERROR_SUCCESS && parameters.show != 0 &&
        !process_copy_in(show, (const void *) (uintptr_t) parameters.show, sizeof(show))) {
        error = ERROR_NOACCESS;
    }
    if (error == ERROR_SUCCESS && !locate(arguments->name, false, &located)) {
        error = ERROR_FILE_NOT_FOUND;
    }
    if (error == ERROR_SUCCESS) {
        memset(&arguments->startup, 0, sizeof(arguments->startup));
        arguments->startup.cb = sizeof(arguments->startup);
        arguments->startup.dwFlags = STARTF_USESHOWWINDOW;
        arguments->startup.wShowWindow = show[1];
        error = read_environment((const void *) (uintptr_t) parameters.environment, arguments);
    }
    if (error == ERROR_SUCCESS) {
        error = start_child(arguments, &located, set, false, 0, &information);
    }
    load_set_end(set);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? error : 0;
    }

    handle_table_close(process_handles(), information.hThread);
    handle_table_close(process_handles(), information.hProcess);
    thread_set_last_error(ERROR_SUCCESS);

    return WINEXEC_STARTED;
}

/*
 * The directory a start by the shell asks for: when it is not there, its
 * drive's root (Q79SHEX nodir), or for a name with no drive the caller's own
 * directory (PROVISIONAL), which an empty one here stands for.
 */
static DWORD take_shell_directory(const char *name, SpawnArguments *arguments)
{
    if (name[0] == '\0' || take_directory(name, arguments) == ERROR_SUCCESS) {
        return ERROR_SUCCESS;
    }
    if (name[1] != ':') {
        arguments->directory[0] = '\0';
        return ERROR_SUCCESS;
    }

    const char root[] = {name[0], ':', '\\', '\0'};

    return take_directory(root, arguments);
}

/* A started child's handles: the process's for a caller that asks for it, the rest closed. */
static void hand_out(const PROCESS_INFORMATION *information, DWORD *process_out)
{
    handle_table_close(process_handles(), information->hThread);
    if (process_out != NULL) {
        *process_out = information->hProcess;
    } else {
        handle_table_close(process_handles(), information->hProcess);
    }
}

/*
 * A command line the kernel holds, started as WinExec starts one, in
 * @p directory when it names one, for SHELL32's ShellExecuteA (ADR-190).
 * The answer is the error, ERROR_SUCCESS for a start.
 */
DWORD k32_start_command(const char *command_line, const char *directory, UINT show,
                        DWORD *process_out)
{
    PROCESS_INFORMATION information;
    SpawnArguments *arguments;
    LoadSet *set;
    Located located;
    size_t length = strlen(command_line);

    if (length >= PROCESS_COMMAND_LINE_SIZE) {
        return ERROR_INVALID_PARAMETER;
    }
    if (begin_start(&set, &arguments) != ERROR_SUCCESS) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    DWORD error = ERROR_SUCCESS;

    memcpy(arguments->command_line, command_line, length + 1);
    if (!locate_in_line(arguments, &located)) {
        error = ERROR_FILE_NOT_FOUND;
    }
    if (error == ERROR_SUCCESS) {
        arguments->startup.cb = sizeof(arguments->startup);
        arguments->startup.dwFlags = STARTF_USESHOWWINDOW;
        arguments->startup.wShowWindow = (WORD) show;
        if (directory != NULL) {
            error = take_shell_directory(directory, arguments);
        }
    }
    if (error == ERROR_SUCCESS) {
        error = read_environment(NULL, arguments);
    }
    if (error == ERROR_SUCCESS) {
        error = start_in_line(arguments, &located, set, false, 0, &information);
    }
    load_set_end(set);
    if (error == ERROR_SUCCESS) {
        hand_out(&information, process_out);
    }

    return error;
}

/*
 * The file App Paths names for a bare @p program, when a drive holds it
 * (PROVISIONAL: Windows 95's WRITE.EXE starts "wordpad.exe" so, as WORDPAD.INF
 * registers it, but the order against the path was not measured).
 */
static bool app_paths_file(const char *program, char full[FILE_PATH_MAX])
{
    char named[FILE_PATH_MAX];
    int32_t part;

    return app_paths_value(program, NULL, named, sizeof(named)) &&
           process_path_full(named, full, &part) == FilePathOk && k32_file_on_drive(full);
}

bool k32_app_paths_known(const char *program)
{
    char full[FILE_PATH_MAX];

    return app_paths_file(program, full);
}

/*
 * Q79SHEX bare_dir, bare: a bare name is looked for in the directory given,
 * else in the current one, then where SearchPathA looks but beside the
 * caller's own program, then where App Paths says, then among the boot's
 * modules (ADR-168); a name with a path names the file there.
 */
static bool locate_for_shell(const char *program, const char *directory, Located *out)
{
    char full[FILE_PATH_MAX];
    char first[FILE_PATH_MAX];
    int32_t part;

    out->path[0] = '\0';
    out->program = NULL;
    out->by_app_paths = false;
    if (!is_bare_name(program)) {
        if (process_path_full(program, full, &part) == FilePathOk && k32_file_on_drive(full)) {
            copy_path(out->path, full);
            return true;
        }
    } else {
        char path[FILE_PATH_MAX];
        bool has_path = kernel32_environment_value("PATH", path, sizeof(path));

        if (directory[0] == '\0' || process_path_full(directory, first, &part) != FilePathOk) {
            copy_path(first, process_current_directory());
        }
        if (kernel32_search(NULL, first, has_path ? path : NULL, program, full)) {
            copy_path(out->path, full);
            return true;
        }
        if (app_paths_file(program, full)) {
            copy_path(out->path, full);
            out->by_app_paths = true;
            return true;
        }
    }
    out->program = find_program(program);

    return out->program != NULL;
}

bool k32_program_found(const char *program, const char *directory)
{
    Located located;

    return locate_for_shell(program, directory, &located);
}

/*
 * Q79SHEX exe, long, bare_dir: the program's full path in quotes, then a
 * space and the parameters whole; a boot module's path is in the root of C:
 * (ADR-156). PROVISIONAL: no parameters give the quoted path alone.
 */
static DWORD quoted_command(const char *program, const Located *located, const char *parameters,
                            SpawnArguments *arguments)
{
    char full[FILE_PATH_MAX];
    int32_t part;

    if (located->program == NULL) {
        copy_path(full, located->path);
    } else if (is_bare_name(program) && strlen(program) + 3 < sizeof(full)) {
        memcpy(full, "C:\\", 3);
        copy_path(full + 3, program);
    } else if (process_path_full(program, full, &part) != FilePathOk) {
        return ERROR_FILE_NOT_FOUND;
    }

    size_t path_length = strlen(full);
    size_t parameters_length = strlen(parameters);
    size_t length = 1 + path_length + 1 + (parameters_length != 0 ? 1 + parameters_length : 0);
    char *line = arguments->command_line;

    if (length >= sizeof(arguments->command_line)) {
        return ERROR_INVALID_PARAMETER;
    }
    line[0] = '"';
    memcpy(line + 1, full, path_length);
    line[1 + path_length] = '"';
    line[2 + path_length] = '\0';
    if (parameters_length != 0) {
        line[2 + path_length] = ' ';
        memcpy(line + 3 + path_length, parameters, parameters_length + 1);
    }

    return ERROR_SUCCESS;
}

/*
 * Q79SHEX: a program ShellExecuteA starts, found by locate_for_shell, given
 * quoted_command's line, and started in the directory given
 * (take_shell_directory), or else in the caller's current directory (exe),
 * with STARTF_USESHOWWINDOW and the show asked.
 */
DWORD k32_start_program(const char *program, const char *parameters, const char *directory,
                        UINT show, DWORD *process_out)
{
    PROCESS_INFORMATION information;
    SpawnArguments *arguments;
    LoadSet *set;
    Located located;

    if (begin_start(&set, &arguments) != ERROR_SUCCESS) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    DWORD error =
        locate_for_shell(program, directory, &located) ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;

    if (error == ERROR_SUCCESS) {
        error = quoted_command(program, &located, parameters, arguments);
    }
    if (error == ERROR_SUCCESS) {
        arguments->startup.cb = sizeof(arguments->startup);
        arguments->startup.dwFlags = STARTF_USESHOWWINDOW;
        arguments->startup.wShowWindow = (WORD) show;
        error = take_shell_directory(directory, arguments);
    }
    if (error == ERROR_SUCCESS) {
        error = read_environment(NULL, arguments);
    }
    if (error == ERROR_SUCCESS && located.by_app_paths) {
        put_app_path(arguments, program);
    }
    if (error == ERROR_SUCCESS) {
        error = start_child(arguments, &located, set, false, 0, &information);
    }
    load_set_end(set);
    if (error == ERROR_SUCCESS) {
        hand_out(&information, process_out);
    }

    return error;
}

/*
 * A running process, by its id: a new handle each time, the last error left
 * alone (Q54PROC open), inheritable when bInheritHandle says so. An id no
 * running process has is NULL with 87 (open_bad); one that has ended is not
 * opened either (PROVISIONAL). The access asked for is not checked.
 */
DWORD WINAPI k32_OpenProcess(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId)
{
    Win32Process *process = process_find_running(dwProcessId);

    (void) dwDesiredAccess;

    if (process == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleProcess, process);

    if (handle == WIN32_HANDLE_NONE) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    process_hold(process);
    handle_table_set_inheritable(process_handles(), handle, bInheritHandle != FALSE);

    return handle;
}

/* The one processor Windows 95 runs on. */
#define PROCESSOR_MASK 1U

BOOL WINAPI k32_GetProcessAffinityMask(DWORD hProcess, DWORD *lpProcessAffinityMask,
                                       DWORD *lpSystemAffinityMask)
{
    DWORD mask = PROCESSOR_MASK;

    /* Both pointers are tried first, whatever the handle is. */
    if (!process_user_writable(lpProcessAffinityMask, sizeof(mask)) ||
        !process_user_writable(lpSystemAffinityMask, sizeof(mask))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (named_process(hProcess) == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    return process_copy_out(lpProcessAffinityMask, &mask, sizeof(mask)) &&
           process_copy_out(lpSystemAffinityMask, &mask, sizeof(mask));
}

/*
 * The Windows a running process's program was made for, its major number in
 * the high word, a 16-bit program's own and not its host's (Q121VER); an id of
 * 0 is the caller's own process. MFC asks it to decide how a program for
 * Windows 3.1 looks.
 */
DWORD WINAPI k32_GetProcessVersion(DWORD dwProcessId)
{
    Win32Process *process =
        dwProcessId != 0 ? process_find_running(dwProcessId) : process_current();

    if (process == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    return process_made_for(process);
}

/* STILL_ACTIVE until the process has ended, its status after (Q54PROC running, reaped). */
BOOL WINAPI k32_GetExitCodeProcess(DWORD hProcess, DWORD *lpExitCode)
{
    const Win32Process *process = named_process(hProcess);

    if (process == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    DWORD code = process_running(process) ? STILL_ACTIVE : process_exit_code_of(process);

    if (!process_copy_out(lpExitCode, &code, sizeof(code))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * The four classes Windows 95 has; any other value is ERROR_INVALID_PRIORITY,
 * after the handle has been looked at. An ended process still takes one while
 * a handle names it, and its threads' own values stay as they were (Q93PRIO).
 * Nothing is scheduled by it (ADR-207).
 */
BOOL WINAPI k32_SetPriorityClass(DWORD hProcess, DWORD dwPriorityClass)
{
    Win32Process *process = named_process(hProcess);

    if (process == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (dwPriorityClass != NORMAL_PRIORITY_CLASS && dwPriorityClass != IDLE_PRIORITY_CLASS &&
        dwPriorityClass != HIGH_PRIORITY_CLASS && dwPriorityClass != REALTIME_PRIORITY_CLASS) {
        thread_set_last_error(ERROR_INVALID_PRIORITY);
        return FALSE;
    }

    process_set_priority_class(process, dwPriorityClass);

    return TRUE;
}

/* 0 with ERROR_INVALID_HANDLE for a handle that names no process. */
DWORD WINAPI k32_GetPriorityClass(DWORD hProcess)
{
    const Win32Process *process = named_process(hProcess);

    if (process == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    }

    return process_priority_class(process);
}

/*
 * Another process ends where its threads are, with the code given, and none
 * of its DLLs hears of it; its threads end with 0xFFFFFFFF. A process that
 * has ended already keeps its code, and the call still answers TRUE, the last
 * error left alone (Q54PROC terminate, terminate2). Ending itself, a process
 * ends as ExitProcess ends it.
 */
BOOL WINAPI k32_TerminateProcess(DWORD hProcess, UINT uExitCode)
{
    Win32Process *process = named_process(hProcess);

    if (process == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (process == process_current()) {
        process_exit(uExitCode);
        return TRUE;
    }

    process_terminate(process, uExitCode);

    return TRUE;
}

static Thread *thread_named(DWORD hThread)
{
    return hThread == K32_PSEUDO_THREAD ? thread_current()
                                        : handle_table_find_thread(process_handles(), hThread);
}

/*
 * As Q113THR and Q113THW found it: the thread is over a moment after the
 * answer, wherever it was and suspended or not, and one that had ended keeps
 * its code. A mutex it owned is free, with nothing said of an owner gone; a
 * critical section stays taken; its windows go with no message to them; and
 * whoever had sent it a message gets 0.
 */
BOOL WINAPI k32_TerminateThread(DWORD hThread, DWORD dwExitCode)
{
    Thread *thread = thread_named(hThread);

    if (thread == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    process_terminate_thread(thread, dwExitCode);

    return TRUE;
}

/* Windows' MAXIMUM_SUSPEND_COUNT: a thread suspended this often refuses another. */
#define SUSPEND_COUNT_MAX 127U

/*
 * Q63PROC's answers (run 5), the same for a thread of another process and
 * for one blocked in a wait: the count before the call, and -1 with
 * ERROR_NO_MORE_ITEMS for a thread that has ended. A thread that never ran
 * is held off the run queue as CREATE_SUSPENDED holds one; any other stops
 * where it next goes back to the program or into it, so a wait it is blocked
 * in may end, and take its object, while it is suspended (PROVISIONAL: NT's
 * takes it only after the resume). Past 127 it answers -1 with
 * ERROR_SIGNAL_REFUSED, as NT does (PROVISIONAL).
 */
DWORD WINAPI k32_SuspendThread(DWORD hThread)
{
    Thread *thread = thread_named(hThread);

    if (thread == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0xFFFFFFFFU;
    }
    if (thread->state == ThreadTerminated) {
        thread_set_last_error(ERROR_NO_MORE_ITEMS);
        return 0xFFFFFFFFU;
    }
    if (thread->suspend_count >= SUSPEND_COUNT_MAX) {
        thread_set_last_error(ERROR_SIGNAL_REFUSED);
        return 0xFFFFFFFFU;
    }

    DWORD previous = thread->suspend_count;

    thread->suspend_count++;
    if (previous == 0) {
        scheduler_hold_new(thread);
    }

    return previous;
}

/*
 * The count before the call (Q54PROC held: 1), -1 with the last error kept
 * for a thread that is not suspended, and -1 with ERROR_NO_MORE_ITEMS for one
 * that has ended (Q63PROC). The last resume queues a thread that never ran,
 * or wakes one held on its way.
 */
DWORD WINAPI k32_ResumeThread(DWORD hThread)
{
    Thread *thread = thread_named(hThread);

    if (thread == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0xFFFFFFFFU;
    }
    if (thread->state == ThreadTerminated) {
        thread_set_last_error(ERROR_NO_MORE_ITEMS);
        return 0xFFFFFFFFU;
    }
    if (thread->suspend_count == 0) {
        return 0xFFFFFFFFU;
    }

    DWORD previous = thread->suspend_count;

    thread->suspend_count--;
    if (thread->suspend_count == 0) {
        if (thread->state == ThreadNew) {
            scheduler_add(thread);
        } else if (thread->state == ThreadBlocked && thread->wait.kind == ThreadWaitSuspended) {
            scheduler_wake(thread, 0);
        }
    }

    return previous;
}
