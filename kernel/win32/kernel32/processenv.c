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
#include "process.h"
#include "process_env.h"
#include "thread.h"
#include "user_access.h"

char *WINAPI k32_GetCommandLineA(void)
{
    return process_env_command_line();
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
static char environment_copy[PROCESS_ENVIRONMENT_SIZE + 1];

static char fold_case(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

/*
 * Where an entry's value starts, or NULL when the entry is not the name's.
 * Names are matched without regard to case, as Windows 95 matches them. The
 * name ends at the first '=' after its first character: Windows keeps entries
 * such as "=C:=C:\", whose name starts with one.
 */
static const char *entry_value(const char *entry, const char *name)
{
    size_t i = 0;

    while (name[i] != '\0') {
        if (entry[i] == '\0' || (i > 0 && entry[i] == '=') ||
            fold_case(entry[i]) != fold_case(name[i])) {
            return NULL;
        }
        i++;
    }

    return i > 0 && entry[i] == '=' ? &entry[i + 1] : NULL;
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

    if (!user_copy_from(process_space(), environment_copy,
                        (uint32_t) (uintptr_t) process_env_block(), PROCESS_ENVIRONMENT_SIZE)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    /* A block a program overwrote may have lost its terminator. */
    environment_copy[PROCESS_ENVIRONMENT_SIZE] = '\0';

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

        if (!process_user_writable(lpBuffer, (uint32_t) length + 1)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        memcpy(lpBuffer, value, length + 1);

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

        memcpy(dll_path, DLL_DIRECTORY, sizeof(DLL_DIRECTORY) - 1);
        memcpy(&dll_path[sizeof(DLL_DIRECTORY) - 1], module->name, sizeof(module->name));
        path = dll_path;
    }

    size_t length = strlen(path);
    DWORD needed = length + 1 < nSize ? (DWORD) length + 1 : nSize;

    /* Only what is about to be written has to be the program's to write. */
    if (!process_user_writable(lpFilename, needed)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    /*
     * The contract's own simplification: a buffer too small copies what fits,
     * still terminates, and reports nothing rather than a length. Win32 returns
     * the truncated length here, and a caller that believed it would read a path
     * that is not the one it asked for.
     */
    if (length + 1 > nSize) {
        for (size_t index = 0; index + 1 < nSize; index++) {
            lpFilename[index] = path[index];
        }

        lpFilename[nSize - 1] = '\0';

        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    for (size_t index = 0; index <= length; index++) {
        lpFilename[index] = path[index];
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
    if (!process_user_writable(lpStartupInfo, sizeof(*lpStartupInfo))) {
        process_abort("GetStartupInfoA");
    }

    process_env_startup_info(process_handles(), lpStartupInfo);
}
