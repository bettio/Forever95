/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * All of this is immutable process state the historical C runtime reads while
 * starting up. None of it is discovered: the profile fixes what a program is
 * told, and the kernel's job is to tell it the same thing every time.
 */

#include "kernel32.h"

#include "handle_table.h"
#include "libk.h"
#include "load_set.h"
#include "process.h"
#include "process_env.h"
#include "thread.h"
#include "user_access.h"

char *WINAPI k32_GetCommandLineA(void)
{
    return process_env_command_line();
}

/* Real on Windows 95, one of the few W calls that is (Q53GAME cmdw). */
uint16_t *WINAPI k32_GetCommandLineW(void)
{
    return process_env_command_line_w();
}

char *WINAPI k32_GetEnvironmentStrings(void)
{
    return process_env_block();
}

/*
 * The block is the program's own memory, which it may have changed in place
 * or taken away, so it is copied out through the program's page tables rather
 * than read where it is. Single CPU, and the kernel is never preempted, so one
 * copy serves every call.
 */
static char environment_copy[PROCESS_ENVIRONMENT_SIZE + 2];

/*
 * A block a program overwrote may have lost its terminators. Two are put
 * back past its end, so that a walk that finishes the last entry finds the
 * end of the block, and never the byte after the copy.
 */
static bool copy_environment(void)
{
    if (!user_copy_from(process_space(), environment_copy,
                        (uint32_t) (uintptr_t) process_env_block(), PROCESS_ENVIRONMENT_SIZE)) {
        return false;
    }
    environment_copy[PROCESS_ENVIRONMENT_SIZE] = '\0';
    environment_copy[PROCESS_ENVIRONMENT_SIZE + 1] = '\0';

    return true;
}

static char fold_case(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

/*
 * Where an entry's value starts, or NULL when the entry is not that of the
 * @p length characters at @p name. Names are matched without regard to case,
 * as Windows 95 matches them. The name ends at the first '=' after its first
 * character: Windows keeps entries such as "=C:=C:\", whose name starts with one.
 */
static const char *named_value(const char *entry, const char *name, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        if (entry[i] == '\0' || (i > 0 && entry[i] == '=') ||
            fold_case(entry[i]) != fold_case(name[i])) {
            return NULL;
        }
    }

    return length > 0 && entry[length] == '=' ? &entry[length + 1] : NULL;
}

static const char *entry_value(const char *entry, const char *name)
{
    return named_value(entry, name, strlen(name));
}

/* The value of the copy's entry for a name, or NULL when it has none. */
static const char *copied_named_value(const char *name, size_t length)
{
    for (const char *entry = environment_copy; *entry != '\0'; entry += strlen(entry) + 1) {
        const char *value = named_value(entry, name, length);

        if (value != NULL) {
            return value;
        }
    }

    return NULL;
}

static const char *copied_value(const char *name)
{
    return copied_named_value(name, strlen(name));
}

bool kernel32_environment_value(const char *name, char *out, size_t size)
{
    const char *value = copy_environment() ? copied_value(name) : NULL;
    size_t length = value != NULL ? strlen(value) : 0;

    if (value == NULL || length >= size) {
        return false;
    }
    memcpy(out, value, length + 1);

    return true;
}

/* Where an expansion goes: the kernel's own memory or the program's. */
typedef bool (*expand_write_t)(void *to, const void *from, uint32_t length);

static bool write_own(void *to, const void *from, uint32_t length)
{
    memcpy(to, from, length);

    return true;
}

typedef struct
{
    char *out;
    uint32_t size;
    expand_write_t write;
    uint32_t place;
    uint32_t total;
    bool missed;
} Expansion;

static uint32_t length_before_percent(const char *text)
{
    uint32_t length = 0U;

    while (text[length] != '\0' && text[length] != '%') {
        length++;
    }

    return length;
}

static bool add_as_written(Expansion *expansion, const char *piece, uint32_t length)
{
    expansion->total += length;

    /* A piece must leave room for a NUL even though plain text is written without one. */
    if (expansion->missed || length >= expansion->size - expansion->place) {
        expansion->missed = true;
        return true;
    }

    if (!expansion->write(expansion->out + expansion->place, piece, length)) {
        return false;
    }
    expansion->place += length;

    return true;
}

static bool add_value(Expansion *expansion, const char *value)
{
    uint32_t length = (uint32_t) strlen(value);

    expansion->total += length;
    if (length >= expansion->size - expansion->place) {
        expansion->missed = true;
        return true;
    }

    if (!expansion->write(expansion->out + expansion->place, value, length + 1U)) {
        return false;
    }

    /* After a miss the place is frozen, so that a later value overwrites this one. */
    if (!expansion->missed) {
        expansion->place += length;
    }

    return true;
}

static bool add_name(Expansion *expansion, const char *piece, uint32_t name_length,
                     bool names_ready)
{
    const char *value = NULL;

    /* An empty name is always unknown, whatever odd entries the environment holds. */
    if (names_ready && name_length != 0U) {
        value = copied_named_value(piece + 1, name_length);
    }

    if (value != NULL && value[0] != '\0') {
        return add_value(expansion, value);
    }

    /* A name with an empty value stays as written too, but it is known and so is no error. */
    if (value == NULL) {
        thread_set_last_error(ERROR_ENVVAR_NOT_FOUND);
    }

    return add_as_written(expansion, piece, name_length + 2U);
}

/*
 * Runs of plain text and names between two '%', one after the other (Q113KRN,
 * exp). In a buffer that is too small, a piece that does not fit is left out
 * whole, and only a value has a NUL after it.
 */
static bool expand(const char *text, char *out, uint32_t size, expand_write_t write,
                   uint32_t *needed_out)
{
    bool names_ready = copy_environment();
    Expansion expansion = {.out = out, .size = size, .write = write};

    while (*text != '\0') {
        uint32_t length;
        bool added;

        if (*text != '%') {
            length = length_before_percent(text);
            added = add_as_written(&expansion, text, length);
        } else {
            uint32_t name_length = length_before_percent(text + 1);

            if (text[1U + name_length] == '%') {
                length = name_length + 2U;
                added = add_name(&expansion, text, name_length, names_ready);
            } else {
                length = name_length + 1U;
                added = add_as_written(&expansion, text, length);
            }
        }

        if (!added) {
            return false;
        }
        text += length;
    }

    /* Only an empty text can get here with size 0 and nothing missed. */
    if (!expansion.missed && size != 0U) {
        if (!write(out + expansion.place, "", 1U)) {
            return false;
        }
    }
    *needed_out = expansion.total + 1U;

    return true;
}

uint32_t kernel32_expand_environment(const char *text, char *out, uint32_t size)
{
    uint32_t needed = 0;

    (void) expand(text, out, size, write_own, &needed);

    return needed;
}

/*
 * A text or a buffer it cannot use is refused with 87 before anything is
 * written, but no buffer at all serves a program that only asks for the size
 * (Q113KRN size0; the rest PROVISIONAL).
 */
DWORD WINAPI k32_ExpandEnvironmentStringsA(const char *lpSrc, char *lpDst, DWORD nSize)
{
    uint32_t length;
    uint32_t needed = 0;
    LoadSet *set;
    void *text;

    if (!process_user_string_length(lpSrc, UINT32_MAX - 1U, &length) ||
        (lpDst != NULL && !process_user_writable(lpDst, 1))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (load_set_begin(&set, length + 1, &text) != ERROR_SUCCESS) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

        return 0;
    }
    if (process_user_string(text, length + 1, lpSrc) != UserAccessOk ||
        !expand(text, lpDst, nSize, process_copy_out, &needed)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        needed = 0;
    }
    load_set_end(set);

    return needed;
}

/*
 * Q70FIO tp, tpm, tp0 and tp3: TMP, else TEMP, else the current directory,
 * with a '\' after a directory that ends in none. A buffer too small for that
 * and its terminator gets the size that would do and is left as it was; the
 * last error is left alone.
 */
DWORD WINAPI k32_GetTempPathA(DWORD nBufferLength, char *lpBuffer)
{
    const char *value = NULL;

    if (copy_environment()) {
        value = copied_value("TMP");
        if (value == NULL) {
            value = copied_value("TEMP");
        }
    }
    if (value == NULL) {
        value = process_current_directory();
    }

    size_t length = strlen(value);
    bool slash = length == 0 || value[length - 1] != '\\';
    DWORD needed = (DWORD) length + (slash ? 2U : 1U);

    if (needed > nBufferLength) {
        return needed;
    }
    if (!process_copy_out(lpBuffer, value, (uint32_t) length) ||
        !process_copy_out(lpBuffer + length, slash ? "\\" : "", slash ? 2U : 1U)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    return needed - 1;
}

DWORD WINAPI k32_GetEnvironmentVariableA(const char *lpName, char *lpBuffer, DWORD nSize)
{
    char name[PROCESS_ENVIRONMENT_SIZE];

    if (lpName == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    switch (process_user_string(name, sizeof(name), lpName)) {
    case UserAccessOk:
        break;

    case UserAccessTooLong:
        /* Longer than the whole block, so no entry can have it as its name. */
        thread_set_last_error(ERROR_ENVVAR_NOT_FOUND);

        return 0;

    case UserAccessFault:
    default:
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    if (!copy_environment()) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    for (const char *entry = environment_copy; *entry != '\0'; entry += strlen(entry) + 1) {
        const char *value = entry_value(entry, name);

        if (value == NULL) {
            continue;
        }

        size_t length = strlen(value);

        /*
         * Too small, and that includes no buffer at all, is answered with the
         * size that would do, terminator included, and the buffer is left
         * alone. The one that fits is answered with the length copied.
         */
        if (length >= nSize) {
            return (DWORD) length + 1;
        }

        if (!process_copy_out(lpBuffer, value, (uint32_t) length + 1)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        return (DWORD) length;
    }

    thread_set_last_error(ERROR_ENVVAR_NOT_FOUND);

    return 0;
}

/*
 * The block GetEnvironmentStrings hands out is the process's own and stays for
 * as long as the process does, so there is nothing to free. Windows 95's own
 * answer for a pointer it never handed out has not been measured.
 */
/* Where the new block is put together before it replaces the program's. */
static char environment_next[PROCESS_ENVIRONMENT_SIZE];

static bool append(size_t *used, const char *text, size_t length)
{
    if (length > sizeof(environment_next) - *used) {
        return false;
    }
    memcpy(&environment_next[*used], text, length);
    *used += length;

    return true;
}

/*
 * The block is edited where GetEnvironmentStrings hands it out, so a pointer
 * a program took earlier sees the change, as on Windows 95 (Q17HEAP). A
 * variable that exists keeps its place and the spelling of its name, in
 * whatever case it is set; a new one goes at the end. An empty value removes
 * the variable, as NULL does. Setting an empty name succeeds and changes
 * nothing.
 */
BOOL WINAPI k32_SetEnvironmentVariableA(const char *lpName, const char *lpValue)
{
    static char name[PROCESS_ENVIRONMENT_SIZE];
    static char value[PROCESS_ENVIRONMENT_SIZE];

    if (lpName == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    value[0] = '\0';

    user_access_result_t name_result = process_user_string(name, sizeof(name), lpName);
    user_access_result_t value_result =
        lpValue == NULL ? UserAccessOk : process_user_string(value, sizeof(value), lpValue);

    if (name_result == UserAccessFault || value_result == UserAccessFault) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }
    if (name_result == UserAccessTooLong || value_result == UserAccessTooLong) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

        return FALSE;
    }
    if (name[0] == '\0') {
        return TRUE;
    }
    if (!copy_environment()) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    size_t value_length = strlen(value);
    size_t used = 0;
    bool placed = false;

    for (const char *entry = environment_copy; *entry != '\0'; entry += strlen(entry) + 1) {
        const char *current = entry_value(entry, name);
        bool fits = true;

        if (current == NULL) {
            fits = append(&used, entry, strlen(entry) + 1);
        } else if (!placed && value_length > 0) {
            fits = append(&used, entry, (size_t) (current - entry)) &&
                   append(&used, value, value_length + 1);
            placed = true;
        }
        if (!fits) {
            thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

            return FALSE;
        }
    }

    static const char equals = '=';
    static const char end = '\0';

    if ((!placed && value_length > 0 &&
         !(append(&used, name, strlen(name)) && append(&used, &equals, 1) &&
           append(&used, value, value_length + 1))) ||
        !append(&used, &end, 1)) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

        return FALSE;
    }

    if (!process_copy_out(process_env_block(), environment_next, (uint32_t) used)) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_FreeEnvironmentStringsA(char *lpszEnvironmentBlock)
{
    (void) lpszEnvironmentBlock;

    return TRUE;
}

/* Where the program is, as process.c names it, and so where its DLLs are too. */
#define DLL_DIRECTORY "C:\\"

DWORD WINAPI k32_GetModuleFileNameA(DWORD hModule, char *lpFilename, DWORD nSize)
{
    if (lpFilename == NULL || nSize == 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    /*
     * Zero and the image base both mean the running executable, and a loaded
     * DLL's handle means that DLL, which lives beside it (ADR-045). Nothing
     * else does: a program asking about a module that is not there has to be
     * told so rather than handed another one's path.
     */
    char dll_path[sizeof(DLL_DIRECTORY) + MODULES_NAME_SIZE];
    const char *path = process_env_module_path(process_env());

    if (hModule != 0 && hModule != process_image_base()) {
        const Module *module = modules_find_handle(process_modules(), hModule);

        if (module == NULL) {
            thread_set_last_error(ERROR_INVALID_HANDLE);

            return 0;
        }

        /* A DLL from a drive is named by its full path in capitals (Q73NAME dllname). */
        path = process_module_path(process_current(), module->slot);
        if (path[0] == '\0') {
            memcpy(dll_path, DLL_DIRECTORY, sizeof(DLL_DIRECTORY) - 1);
            memcpy(&dll_path[sizeof(DLL_DIRECTORY) - 1], module->name, sizeof(module->name));
            path = dll_path;
        }
    }

    size_t length = strlen(path);
    bool fits = length + 1 <= nSize;
    DWORD needed = fits ? (DWORD) length + 1 : nSize;
    const char terminator = '\0';

    /*
     * The contract's own simplification: a buffer too small copies what fits,
     * still terminates, and reports nothing rather than a length. Win32 returns
     * the truncated length here, and a caller that believed it would read a path
     * that is not the one it asked for. Only what is about to be written has
     * to be the program's to write, and all of it is, before any is written.
     */
    if (!process_user_writable(lpFilename, needed) ||
        !process_copy_out(lpFilename, path, needed - 1) ||
        !process_copy_out(&lpFilename[needed - 1], &terminator, 1)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    if (!fits) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    /* The count excludes the terminating NUL, which is what a caller building a
     * longer path from it has to be given. */
    return (DWORD) length;
}

void WINAPI k32_GetStartupInfoA(STARTUPINFOA *lpStartupInfo)
{
    /*
     * The contract calls a null block an application fault rather than something
     * to recover from (ADR-031). The call has no way to report failure, so any
     * other block the program could not write is the same fault (ADR-057).
     */
    STARTUPINFOA info;

    process_env_startup_info(process_env(), process_handles(), &info);

    if (!process_copy_out(lpStartupInfo, &info, sizeof(info))) {
        process_abort("GetStartupInfoA");
    }
}
