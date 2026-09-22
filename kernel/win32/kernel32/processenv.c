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

#include "libk.h"
#include "process.h"
#include "thread.h"

char *WINAPI k32_GetCommandLineA(void)
{
    return process_command_line();
}

char *WINAPI k32_GetEnvironmentStrings(void)
{
    return process_environment();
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
    const char *path = process_module_path();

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

    process_startup_info(lpStartupInfo);
}
