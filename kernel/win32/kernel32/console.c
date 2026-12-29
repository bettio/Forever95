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
#include "process_env.h"
#include "process_spawn.h"
#include "thread.h"
#include "user_startup.h"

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

/*
 * Q75FIO2 con: CON opened to write is a screen buffer whose mode is refused
 * (6), the output left alone; an input's mode is answered, error 6 set all
 * the same, as SetConsoleMode sets it (Q57CON setmode; PROVISIONAL for
 * CONIN$ and the standard input, which the probes read only through CON).
 */
BOOL WINAPI k32_GetConsoleMode(DWORD hConsoleHandle, DWORD *lpMode)
{
    Console *console = k32_console_input(hConsoleHandle);
    ConsoleBuffer *buffer = k32_console_output(hConsoleHandle);
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hConsoleHandle);
    DWORD mode;

    if (console != NULL) {
        mode = console->input.mode;
    } else if (buffer != NULL && (entry == NULL || !entry->modeless)) {
        mode = buffer->screen.mode;
    } else {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!process_copy_out(lpMode, &mode, sizeof(mode))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (console != NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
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

/* At most this many raw keys a read, which a DOS host makes at every stop. */
#define RAW_READ_MAX 16U

/*
 * Whether the console's raw keys still have their DOS host: running, and
 * attached to it. A host that has gone is forgotten here, with what it had
 * not read, so that nothing in a process's end needs to know of raw keys.
 * PROVISIONAL: no test has a host leave its console while it runs, which
 * DOSHOST never does; only the end of a host is held.
 */
static bool raw_owned(Console *console)
{
    Win32Process *owner = console->raw_pid != 0 ? process_find_running(console->raw_pid) : NULL;

    if (owner == NULL || process_console_of(owner) != console) {
        console->raw_pid = 0;
        console->raw_count = 0;
        return false;
    }

    return true;
}

uint32_t k32_console_raw_serve(uint32_t handle, uint32_t take)
{
    Console *console = k32_console_input(handle);
    Win32Process *process = process_current();

    if (console == NULL || process_console_of(process) != console) {
        return FALSE;
    }
    if (take != 0) {
        console->raw_pid = process_id(process);
    } else if (console->raw_pid == process_id(process)) {
        console->raw_pid = 0;
    } else {
        return FALSE;
    }
    console->raw_head = 0;
    console->raw_count = 0;

    return TRUE;
}

uint32_t k32_console_raw_offer(uint32_t handle, uint32_t record_address)
{
    Console *console = k32_console_input(handle);
    ConsoleRecord record;

    if (console == NULL || console->view_pid != process_id(process_current()) ||
        !raw_owned(console)) {
        return 0;
    }
    if (record_address == 0) {
        return 1;
    }
    if (!process_copy_in(&record, (const void *) (uintptr_t) record_address, sizeof(record)) ||
        (record.type != CONSOLE_RECORD_KEY && record.type != CONSOLE_RECORD_MOUSE)) {
        return 0;
    }
    (void) console_raw_push(console, &record);

    return 1;
}

/*
 * The word is the two programs' own matter, the host's and the window's:
 * who may leave it and who may read it is all that is decided here, and one
 * answer the kernel gives the viewer itself: that the console has ended and
 * its owner gone, which is when the view closes its window (ADR-322). The
 * viewer's handle is therefore looked up as it is, an ended console's too,
 * which every other call takes for a handle that names nothing.
 */
uint32_t k32_console_host_serve(uint32_t handle, uint32_t word)
{
    Console *console = handle_table_find_console_input(process_handles(), handle);
    Win32Process *process = process_current();

    if (console == NULL) {
        return 0;
    }
    if (console->view_pid == process_id(process)) {
        return console_gone(console) ? CONSOLE_HOST_GONE : console->host_word;
    }
    if (process_console_of(process) != console) {
        return 0;
    }
    console->host_word = word;

    return TRUE;
}

uint32_t k32_console_raw_read(uint32_t block_address)
{
    uint32_t block[3];
    ConsoleRecord records[RAW_READ_MAX];

    if (!process_copy_in(block, (const void *) (uintptr_t) block_address, sizeof(block))) {
        return 0;
    }

    Console *console = k32_console_input(block[0]);

    if (console == NULL || console->raw_pid != process_id(process_current()) ||
        !raw_owned(console)) {
        return 0;
    }

    uint32_t taken =
        console_raw_take(console, records, block[2] < RAW_READ_MAX ? block[2] : RAW_READ_MAX);

    if (taken != 0 &&
        !process_copy_out((void *) (uintptr_t) block[1], records, taken * sizeof(records[0]))) {
        return 0;
    }

    return taken;
}

uint32_t k32_console_mirror_serve(uint32_t block_address)
{
    uint32_t block[3];
    uint8_t chunk[CONSOLE_CHUNK];

    if (!process_copy_in(block, (const void *) (uintptr_t) block_address, sizeof(block))) {
        return FALSE;
    }

    ConsoleBuffer *buffer = k32_console_output(block[0]);

    if (buffer == NULL || buffer->console == NULL) {
        return FALSE;
    }
    for (uint32_t done = 0; done < block[2];) {
        uint32_t part = block[2] - done < CONSOLE_CHUNK ? block[2] - done : CONSOLE_CHUNK;

        if (!process_copy_in(chunk, (const uint8_t *) (uintptr_t) block[1] + done, part)) {
            return FALSE;
        }
        console_mirror(buffer->console, chunk, part);
        done += part;
    }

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
        console_mirror(buffer->console, chunk, part);
        written += part;
    }
    *written_out = written;
    if (buffer == buffer->console->active) {
        console_changed(buffer->console);
    }

    return true;
}

/*
 * What the input holds for a read now: a whole line in line mode, cooked
 * from the records as far as they go, or else the characters the records
 * hold. A line that reads as the end of the input counts as found.
 */
static bool take_input(Console *console, uint8_t *chunk, uint32_t wanted, bool file,
                       uint32_t *got_out)
{
    ConsoleInput *input = &console->input;

    if ((input->mode & CONSOLE_INPUT_LINE_MODE) != 0) {
        ConsoleScreen *echo = (input->mode & CONSOLE_INPUT_ECHO) != 0 && console->active != NULL
                                  ? &console->active->screen
                                  : NULL;

        if (!console_input_cook(input, echo)) {
            return false;
        }
        *got_out = console_input_take_line(input, chunk, wanted, file);
        return true;
    }
    *got_out = console_input_take_chars(input, chunk, wanted);

    return *got_out != 0;
}

/*
 * A read waits until there is something to read, as Windows 95's did for
 * Q57CON's reader thread, or until the console ends (PROVISIONAL: answered
 * then as a handle that names nothing).
 */
bool k32_console_read(Console *console, void *lpBuffer, DWORD size, DWORD *read_out, bool file)
{
    uint8_t chunk[CONSOLE_CHUNK];
    uint32_t wanted = size < CONSOLE_CHUNK ? size : CONSOLE_CHUNK;
    uint32_t got = 0;

    for (;;) {
        if (console->ended) {
            thread_set_last_error(ERROR_INVALID_HANDLE);
            return false;
        }
        bool taken = wanted == 0 || take_input(console, chunk, wanted, file, &got);

        /* What was typed was echoed as it was taken. */
        if ((console->input.mode & CONSOLE_INPUT_ECHO) != 0) {
            console_changed(console);
        }
        if (taken) {
            break;
        }
        thread_wait_for_console(console, THREAD_NO_DEADLINE);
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
    /* Reading waits for a record (PROVISIONAL: so NT's does; Q57CON read with records waiting). */
    while (take && nLength != 0 && console_input_count(&console->input) == 0) {
        thread_wait_for_console(console, THREAD_NO_DEADLINE);
        if (console->ended) {
            thread_set_last_error(ERROR_INVALID_HANDLE);
            return FALSE;
        }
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

BOOL WINAPI k32_ReadConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead)
{
    return copy_records(hConsoleInput, lpBuffer, nLength, lpNumberOfEventsRead, true);
}

/*
 * Q57CON ctrlh: adding a handler and turning Ctrl+C off or on are TRUE;
 * removing a handler answered FALSE, even one that was added, so a handler
 * stays once added (PROVISIONAL). A process keeps PROCESS_CTRL_HANDLERS at
 * most, and one more is refused with error 8 (PROVISIONAL).
 */
BOOL WINAPI k32_SetConsoleCtrlHandler(DWORD HandlerRoutine, BOOL Add)
{
    if (HandlerRoutine == 0) {
        process_set_ctrl_c_ignored(Add != FALSE);
        return TRUE;
    }
    if (!Add) {
        return FALSE;
    }
    if (!process_add_ctrl_handler(HandlerRoutine)) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    return TRUE;
}

/*
 * The standard handles a new console takes over, unless the process was
 * started with handles of its own, which it keeps (Q57CON alloc: TSTRUN's
 * stayed; PROVISIONAL past that case, NT's rule).
 */
static bool give_std_handles(Console *console)
{
    STARTUPINFOA startup;
    ProcessHandles *handles = process_handles();

    process_env_startup_info(process_env(), handles, &startup);
    if ((startup.dwFlags & STARTF_USESTDHANDLES) != 0) {
        return false;
    }

    uint32_t input = handle_table_add(handles, Win32HandleConsoleInput, console);
    uint32_t output = handle_table_add(handles, Win32HandleConsoleOutput, console->active);
    uint32_t error = handle_table_add(handles, Win32HandleConsoleOutput, console->active);

    if (input != WIN32_HANDLE_NONE) {
        console_hold(console);
        handle_table_give_std_handle(handles, STD_INPUT_HANDLE, input);
    }
    if (output != WIN32_HANDLE_NONE) {
        console_buffer_hold(console->active);
        handle_table_give_std_handle(handles, STD_OUTPUT_HANDLE, output);
    }
    if (error != WIN32_HANDLE_NONE) {
        console_buffer_hold(console->active);
        handle_table_give_std_handle(handles, STD_ERROR_HANDLE, error);
    }

    return true;
}

/*
 * Q57CON alloc: a process with no console gets one, titled after its
 * program, keeping the last error; one that has a console is refused with
 * error 1. Every console taken answers error 8 (PROVISIONAL).
 */
BOOL WINAPI k32_AllocConsole(void)
{
    Win32Process *process = process_current();
    char title[CONSOLE_TITLE_SIZE];

    if (process_console_of(process) != NULL) {
        thread_set_last_error(ERROR_INVALID_FUNCTION);
        return FALSE;
    }
    console_title_of_program(process_env_module_path(process_env()), title);

    Console *console = console_create(process_id(process), title);

    if (console == NULL) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    process_join_console(process, console);
    /*
     * The console has a window; it is mirrored only when it took the
     * standard output, as Q57CON's, which kept TSTRUN's file, was not.
     */
    console_show(console, give_std_handles(console));
    process_spawn_view(console, NULL);

    return TRUE;
}

/*
 * Q57CON freecon: the console is left, with the last error set to 0, and
 * one not attached to any is refused with error 1. The last process to
 * leave ends it, and its handles then name nothing (Q57CON `after`).
 */
BOOL WINAPI k32_FreeConsole(void)
{
    Win32Process *process = process_current();

    if (process_console_of(process) == NULL) {
        thread_set_last_error(ERROR_INVALID_FUNCTION);
        return FALSE;
    }
    process_leave_console(process);
    thread_set_last_error(ERROR_SUCCESS);

    return TRUE;
}

/*
 * Ctrl+C or Ctrl+Break for every process attached to the caller's console,
 * or for the one a nonzero group names (PROVISIONAL: NT's process groups;
 * Windows 95's were not measured). Any other event, or a group no process
 * attached has, is refused with error 87 (PROVISIONAL).
 */
BOOL WINAPI k32_GenerateConsoleCtrlEvent(DWORD dwCtrlEvent, DWORD dwProcessGroupId)
{
    Console *console = process_console();

    if (console == NULL || console->ended) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (dwCtrlEvent > PROCESS_CTRL_BREAK_EVENT ||
        !process_ctrl_event(console, dwCtrlEvent, dwProcessGroupId)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_FlushConsoleInputBuffer(DWORD hConsoleInput)
{
    Console *console = k32_console_input(hConsoleInput);

    if (console == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    console_input_flush(&console->input);

    return TRUE;
}

/*
 * Records join the input as they are given (PROVISIONAL: whether Windows 95
 * reworks them, or acts on a Ctrl+C among them, was not measured); what the
 * input has no room for is dropped, and the count says so.
 */
BOOL WINAPI k32_WriteConsoleInputA(DWORD hConsoleInput, const void *lpBuffer, DWORD nLength,
                                   DWORD *lpNumberOfEventsWritten)
{
    Console *console = k32_console_input(hConsoleInput);
    const uint8_t *from = lpBuffer;
    DWORD written = 0;

    if (console == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    for (; written < nLength; written++) {
        ConsoleRecord record;

        if (!process_copy_in(&record, from + written * sizeof(record), sizeof(record))) {
            if (written != 0) {
                console_wake_readers(console);
            }
            thread_set_last_error(ERROR_NOACCESS);
            return FALSE;
        }
        if (console_input_push(&console->input, &record, 1) == 0) {
            break;
        }
    }
    if (written != 0) {
        console_wake_readers(console);
    }
    if (!process_copy_out(lpNumberOfEventsWritten, &written, sizeof(written))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* A two-button mouse (PROVISIONAL: unmeasured). */
BOOL WINAPI k32_GetNumberOfConsoleMouseButtons(DWORD *lpNumberOfMouseButtons)
{
    DWORD buttons = 2;

    if (!process_copy_out(lpNumberOfMouseButtons, &buttons, sizeof(buttons))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * The console's code pages are the machine's OEM one, 437 (PROVISIONAL:
 * unmeasured; SetConsoleCP and SetConsoleOutputCP are stubs on Windows 95,
 * so nothing changes them).
 */
#define CONSOLE_CODE_PAGE 437U

UINT WINAPI k32_GetConsoleCP(void)
{
    return CONSOLE_CODE_PAGE;
}

UINT WINAPI k32_GetConsoleOutputCP(void)
{
    return CONSOLE_CODE_PAGE;
}
