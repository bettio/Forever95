/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The console calls on a console's handles, CONIN$ and CONOUT$ (ADR-170):
 * its modes, text written onto its screen buffer, and the records and lines
 * read from its input, each as Q57CON measured Windows 95's. A standard
 * handle that went to a file or a device rather than a console fails them,
 * as TSTRUN's redirected handles did (Q57CON `mode`).
 */

#include "kernel32.h"

#include "console.h"
#include "handle_table.h"
#include "process.h"
#include "thread.h"

/* What one copy to or from a program moves at most, kept small for the kernel stack. */
#define CONSOLE_CHUNK 256U

/* A console that has ended answers as a handle that names nothing (Q57CON `after`). */
Console *k32_console_input(DWORD handle)
{
    Console *console = handle_table_find_console_input(process_handles(), handle);

    return console != NULL && !console->ended ? console : NULL;
}

ConsoleBuffer *k32_console_output(DWORD handle)
{
    ConsoleBuffer *buffer = handle_table_find_console_output(process_handles(), handle);

    return buffer != NULL && buffer->console != NULL ? buffer : NULL;
}

BOOL WINAPI k32_GetConsoleMode(DWORD hConsoleHandle, DWORD *lpMode)
{
    Console *console = k32_console_input(hConsoleHandle);
    ConsoleBuffer *buffer = k32_console_output(hConsoleHandle);
    DWORD mode;

    if (console != NULL) {
        mode = console->input.mode;
    } else if (buffer != NULL) {
        mode = buffer->screen.mode;
    } else {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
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
    Console *console = k32_console_input(hConsoleHandle);
    ConsoleBuffer *buffer = k32_console_output(hConsoleHandle);

    if (console != NULL) {
        if ((dwMode & ~CONSOLE_INPUT_MODES) != 0 ||
            ((dwMode & CONSOLE_INPUT_ECHO) != 0 && (dwMode & CONSOLE_INPUT_LINE_MODE) == 0)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        console->input.mode = dwMode;
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return TRUE;
    }
    if (buffer == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if ((dwMode & ~CONSOLE_SCREEN_MODES) != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    buffer->screen.mode = dwMode;

    return TRUE;
}

bool k32_console_write(ConsoleBuffer *buffer, const void *lpBuffer, DWORD count, DWORD *written_out)
{
    const uint8_t *from = lpBuffer;
    uint8_t chunk[CONSOLE_CHUNK];
    DWORD written = 0;

    if (buffer->console == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return false;
    }
    while (written < count) {
        DWORD part = count - written < CONSOLE_CHUNK ? count - written : CONSOLE_CHUNK;

        if (!process_copy_in(chunk, from + written, part)) {
            thread_set_last_error(ERROR_NOACCESS);
            return false;
        }
        console_screen_write(&buffer->screen, chunk, part);
        written += part;
    }
    *written_out = written;

    return true;
}

/*
 * A line is cooked from the records as far as they go, and read once it is
 * whole; without line input, what characters the records hold are read. A
 * read that finds nothing yet answers with nothing (PROVISIONAL: Windows 95
 * waits).
 */
bool k32_console_read(Console *console, void *lpBuffer, DWORD size, DWORD *read_out, bool file)
{
    ConsoleInput *input = &console->input;
    uint8_t chunk[CONSOLE_CHUNK];
    uint32_t wanted = size < CONSOLE_CHUNK ? size : CONSOLE_CHUNK;
    uint32_t got = 0;

    if (console->ended) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return false;
    }
    if ((input->mode & CONSOLE_INPUT_LINE_MODE) != 0) {
        ConsoleScreen *echo = (input->mode & CONSOLE_INPUT_ECHO) != 0 && console->active != NULL
                                  ? &console->active->screen
                                  : NULL;

        if (console_input_cook(input, echo)) {
            got = console_input_take_line(input, chunk, wanted, file);
        }
    } else {
        got = console_input_take_chars(input, chunk, wanted);
    }
    if (!process_copy_out(lpBuffer, chunk, got)) {
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }
    *read_out = got;

    return true;
}

BOOL WINAPI k32_WriteConsoleA(DWORD hConsoleOutput, const void *lpBuffer,
                              DWORD nNumberOfCharsToWrite, DWORD *lpNumberOfCharsWritten,
                              void *lpReserved)
{
    ConsoleBuffer *buffer = k32_console_output(hConsoleOutput);
    DWORD written = 0;

    (void) lpReserved;

    if (buffer == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!k32_console_write(buffer, lpBuffer, nNumberOfCharsToWrite, &written)) {
        return FALSE;
    }
    if (lpNumberOfCharsWritten != NULL &&
        !process_copy_out(lpNumberOfCharsWritten, &written, sizeof(written))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_ReadConsoleA(DWORD hConsoleInput, void *lpBuffer, DWORD nNumberOfCharsToRead,
                             DWORD *lpNumberOfCharsRead, void *lpReserved)
{
    Console *console = k32_console_input(hConsoleInput);
    DWORD read = 0;

    (void) lpReserved;

    if (console == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!k32_console_read(console, lpBuffer, nNumberOfCharsToRead, &read, false)) {
        return FALSE;
    }
    if (!process_copy_out(lpNumberOfCharsRead, &read, sizeof(read))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_GetNumberOfConsoleInputEvents(DWORD hConsoleInput, DWORD *lpNumberOfEvents)
{
    Console *console = k32_console_input(hConsoleInput);
    DWORD count;

    if (console == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    count = console_input_count(&console->input);
    if (!process_copy_out(lpNumberOfEvents, &count, sizeof(count))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * The oldest records, taken only once the program has them, so a buffer it
 * cannot write loses none.
 */
static BOOL copy_records(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                         DWORD *lpNumberOfEventsRead, bool take)
{
    Console *console = k32_console_input(hConsoleInput);
    uint8_t *to = lpBuffer;
    DWORD copied = 0;

    if (console == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    DWORD count = console_input_count(&console->input);
    DWORD wanted = nLength < count ? nLength : count;

    for (; copied < wanted; copied++) {
        if (!process_copy_out(to + copied * sizeof(ConsoleRecord),
                              console_input_at(&console->input, copied), sizeof(ConsoleRecord))) {
            thread_set_last_error(ERROR_NOACCESS);
            return FALSE;
        }
    }
    if (!process_copy_out(lpNumberOfEventsRead, &copied, sizeof(copied))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (take) {
        console_input_drop(&console->input, copied);
    }

    return TRUE;
}

BOOL WINAPI k32_PeekConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead)
{
    return copy_records(hConsoleInput, lpBuffer, nLength, lpNumberOfEventsRead, false);
}

/* Windows 95 waits for a record; none waiting is answered at once (PROVISIONAL). */
BOOL WINAPI k32_ReadConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead)
{
    return copy_records(hConsoleInput, lpBuffer, nLength, lpNumberOfEventsRead, true);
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
