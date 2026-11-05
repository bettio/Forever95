/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The console calls a C runtime makes, on the standard handles, which are
 * the console here: their modes as Q57CON read Windows 95's, text read and
 * written as ReadFile and WriteFile do, and an input that never holds
 * keyboard records, since no key reaches a console here (ADR-156).
 */

#include "kernel32.h"

#include "handle_table.h"
#include "process.h"
#include "thread.h"

#define ENABLE_LINE_INPUT 0x0002U
#define ENABLE_ECHO_INPUT 0x0004U
#define CONSOLE_INPUT_MODES 0x001FU
#define CONSOLE_OUTPUT_MODES 0x0003U

static const Win32HandleEntry *console_of(DWORD handle)
{
    return handle_table_find_device(process_handles(), handle);
}

BOOL WINAPI k32_GetConsoleMode(DWORD hConsoleHandle, DWORD *lpMode)
{
    const Win32HandleEntry *entry = console_of(hConsoleHandle);
    DWORD mode;

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    mode = process_console_mode(entry->type == Win32HandleCharInput);
    if (!process_copy_out(lpMode, &mode, sizeof(mode))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * Q57CON setmode: echo without line input, or a bit no mode has, is error 87.
 * A good input mode is kept and answered TRUE with error 6 set all the same;
 * a good output mode leaves the last error alone.
 */
BOOL WINAPI k32_SetConsoleMode(DWORD hConsoleHandle, DWORD dwMode)
{
    const Win32HandleEntry *entry = console_of(hConsoleHandle);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (entry->type == Win32HandleCharInput) {
        if ((dwMode & ~CONSOLE_INPUT_MODES) != 0 ||
            ((dwMode & ENABLE_ECHO_INPUT) != 0 && (dwMode & ENABLE_LINE_INPUT) == 0)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        process_set_console_mode(true, dwMode);
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return TRUE;
    }
    if ((dwMode & ~CONSOLE_OUTPUT_MODES) != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    process_set_console_mode(false, dwMode);

    return TRUE;
}

BOOL WINAPI k32_WriteConsoleA(DWORD hConsoleOutput, const void *lpBuffer,
                              DWORD nNumberOfCharsToWrite, DWORD *lpNumberOfCharsWritten,
                              void *lpReserved)
{
    (void) lpReserved;

    return k32_WriteFile(hConsoleOutput, lpBuffer, nNumberOfCharsToWrite, lpNumberOfCharsWritten,
                         NULL);
}

BOOL WINAPI k32_ReadConsoleA(DWORD hConsoleInput, void *lpBuffer, DWORD nNumberOfCharsToRead,
                             DWORD *lpNumberOfCharsRead, void *lpReserved)
{
    (void) lpReserved;

    return k32_ReadFile(hConsoleInput, lpBuffer, nNumberOfCharsToRead, lpNumberOfCharsRead, NULL);
}

/* No key reaches a console here, so its input never holds a record. */
static BOOL no_records(DWORD hConsoleInput, DWORD *lpCount)
{
    const Win32HandleEntry *entry = console_of(hConsoleInput);
    DWORD none = 0;

    if (entry == NULL || entry->type != Win32HandleCharInput) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!process_copy_out(lpCount, &none, sizeof(none))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_GetNumberOfConsoleInputEvents(DWORD hConsoleInput, DWORD *lpNumberOfEvents)
{
    return no_records(hConsoleInput, lpNumberOfEvents);
}

BOOL WINAPI k32_PeekConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead)
{
    (void) lpBuffer;
    (void) nLength;

    return no_records(hConsoleInput, lpNumberOfEventsRead);
}

/*
 * Windows 95 would wait for a record; none can come here, so the call
 * answers at once with none read rather than never (PROVISIONAL).
 */
BOOL WINAPI k32_ReadConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead)
{
    (void) lpBuffer;
    (void) nLength;

    return no_records(hConsoleInput, lpNumberOfEventsRead);
}

/*
 * Q57CON ctrlh: adding a handler and turning Ctrl+C off or on are TRUE;
 * removing a handler answered FALSE, even one that was added. No Ctrl+C
 * reaches a program here, so none is ever called.
 */
BOOL WINAPI k32_SetConsoleCtrlHandler(DWORD HandlerRoutine, BOOL Add)
{
    return HandlerRoutine == 0 || Add ? TRUE : FALSE;
}
