/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Four handle calls that the Visual C++ 2.0 printf program imports and that a
 * normal run never makes. They are exercised here instead, and judged by the
 * program as the M9 to M13 ones are.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall SetStdHandle(unsigned long nStdHandle, void *hHandle);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall FlushFileBuffers(void *hFile);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define ERROR_INVALID_FUNCTION 1
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6

#define INVALID_HANDLE_VALUE ((void *) -1)
#define INVALID_SET_FILE_POINTER 0xFFFFFFFFUL

#define FILE_BEGIN 0
#define FILE_END 2

/* Values no handle table issues: off the stride, and below where it starts. */
#define BAD_HANDLE ((void *) 0x1235)
#define LOW_HANDLE ((void *) 0x10)

/* Parked in a standard slot to show the slot takes a value it cannot resolve. */
#define PARKED_HANDLE ((void *) 0x5678)

/* The high half a failed SetFilePointer must leave exactly where it was. */
#define HIGH_SENTINEL 0x77

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int fails_with(int ok, unsigned long expected_error)
{
    unsigned long error;

    CALL(error = GetLastError());

    return ok == 0 && error == expected_error;
}

/*
 * The partial line and the rest of it have to reach the log as one line; the
 * harness asserts "FLUSH=ABC" and rejects "FLUSH=AB" on a line of its own.
 */
static int check_flush_output(void *out)
{
    int flushed;
    int wrote_head;
    int wrote_tail;

    CALL(wrote_head = app_write_text(out, "FLUSH=AB"));
    CALL(flushed = FlushFileBuffers(out));
    CALL(wrote_tail = app_write_text(out, "C\n"));

    return wrote_head && flushed != 0 && wrote_tail;
}

static int check_flush_input(void *in)
{
    int ok;

    CALL(ok = FlushFileBuffers(in));

    return fails_with(ok, ERROR_ACCESS_DENIED);
}

static int check_flush_bad(void)
{
    int ok;

    CALL(ok = FlushFileBuffers(BAD_HANDLE));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(ok = FlushFileBuffers(INVALID_HANDLE_VALUE));

    return fails_with(ok, ERROR_INVALID_HANDLE);
}

static int seek_is_refused(void *handle)
{
    long high = HIGH_SENTINEL;
    unsigned long low;
    unsigned long error;

    CALL(low = SetFilePointer(handle, 0, &high, FILE_END));
    CALL(error = GetLastError());

    return low == INVALID_SET_FILE_POINTER && error == ERROR_INVALID_FUNCTION &&
           high == HIGH_SENTINEL;
}

static int check_seek_bad(void)
{
    unsigned long low;
    unsigned long error;

    CALL(low = SetFilePointer(BAD_HANDLE, 0, 0, FILE_BEGIN));
    CALL(error = GetLastError());

    return low == INVALID_SET_FILE_POINTER && error == ERROR_INVALID_HANDLE;
}

static int check_close_bad(void)
{
    int ok;

    CALL(ok = CloseHandle(0));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(ok = CloseHandle(LOW_HANDLE));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(ok = CloseHandle(BAD_HANDLE));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(ok = CloseHandle(INVALID_HANDLE_VALUE));

    return fails_with(ok, ERROR_INVALID_HANDLE);
}

/* A refused selector must also leave every real one as it was. */
static int check_setstd_bad_selector(void *out)
{
    int ok;
    void *now;

    CALL(ok = SetStdHandle((unsigned long) -13, out));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(ok = SetStdHandle(0, BAD_HANDLE));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(now = GetStdHandle(STD_OUTPUT_HANDLE));

    return now == out;
}

/*
 * stdout pointed at the stderr handle, used through the value GetStdHandle
 * gives back, and then put back. The write is evidence as well: "REDIRECT=OK"
 * reaches the log only through the handle the slot was given.
 */
static int check_setstd_redirect(void *out, void *err)
{
    int ok;
    void *now;
    int wrote;

    CALL(ok = SetStdHandle(STD_OUTPUT_HANDLE, err));
    CALL(now = GetStdHandle(STD_OUTPUT_HANDLE));

    if (ok == 0 || now != err) {
        return 0;
    }

    CALL(wrote = app_write_text(now, "REDIRECT=OK\n"));
    CALL(ok = SetStdHandle(STD_OUTPUT_HANDLE, out));
    CALL(now = GetStdHandle(STD_OUTPUT_HANDLE));

    return wrote && ok != 0 && now == out;
}

static int check_setstd_unvalidated(void *in)
{
    int ok;
    void *now;

    CALL(ok = SetStdHandle(STD_INPUT_HANDLE, PARKED_HANDLE));
    CALL(now = GetStdHandle(STD_INPUT_HANDLE));

    if (ok == 0 || now != PARKED_HANDLE) {
        return 0;
    }

    CALL(ok = SetStdHandle(STD_INPUT_HANDLE, in));
    CALL(now = GetStdHandle(STD_INPUT_HANDLE));

    return ok != 0 && now == in;
}

/* Each of the calls that succeeds here would be the one to clear it. */
static int check_keeps_last_error(void *in, void *out)
{
    int ok;
    unsigned long error;
    int flushed;
    int set;

    CALL(ok = FlushFileBuffers(in));

    if (!fails_with(ok, ERROR_ACCESS_DENIED)) {
        return 0;
    }

    CALL(flushed = FlushFileBuffers(out));
    CALL(set = SetStdHandle(STD_OUTPUT_HANDLE, out));
    CALL(error = GetLastError());

    return flushed != 0 && set != 0 && error == ERROR_ACCESS_DENIED;
}

/*
 * stderr closed: the slot still answers with the value, the value no longer
 * names anything, and stdout, which shares the device, still writes. A write
 * that got through would prefix the evidence line and break it.
 */
static int check_close_std(void *out, void *err)
{
    int ok;
    void *now;
    unsigned long written = 0;

    CALL(ok = CloseHandle(err));
    CALL(now = GetStdHandle(STD_ERROR_HANDLE));

    if (ok == 0 || now != err) {
        return 0;
    }

    CALL(ok = WriteFile(err, "X", 1, &written, 0));

    if (!fails_with(ok, ERROR_INVALID_HANDLE)) {
        return 0;
    }

    CALL(ok = app_write_text(out, "AFTER-CLOSE=OK\n"));

    return ok;
}

static int check_close_twice(void *err)
{
    int ok;

    CALL(ok = CloseHandle(err));

    return fails_with(ok, ERROR_INVALID_HANDLE);
}

void mainCRTStartup(void)
{
    void *in;
    void *out;
    void *err;

    CALL(in = GetStdHandle(STD_INPUT_HANDLE));
    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));
    CALL(err = GetStdHandle(STD_ERROR_HANDLE));

    if (check_flush_output(out)) {
        checks |= APP_HANDLES_FLUSH_OUTPUT;
    }

    if (check_flush_input(in)) {
        checks |= APP_HANDLES_FLUSH_INPUT_DENIED;
    }

    if (check_flush_bad()) {
        checks |= APP_HANDLES_FLUSH_BAD;
    }

    if (seek_is_refused(out) && seek_is_refused(in)) {
        checks |= APP_HANDLES_SEEK_CHAR;
    }

    if (check_seek_bad()) {
        checks |= APP_HANDLES_SEEK_BAD;
    }

    if (check_close_bad()) {
        checks |= APP_HANDLES_CLOSE_BAD;
    }

    if (check_setstd_bad_selector(out)) {
        checks |= APP_HANDLES_SETSTD_BAD_SELECTOR;
    }

    if (check_setstd_redirect(out, err)) {
        checks |= APP_HANDLES_SETSTD_REDIRECT;
    }

    if (check_setstd_unvalidated(in)) {
        checks |= APP_HANDLES_SETSTD_UNVALIDATED;
    }

    if (check_keeps_last_error(in, out)) {
        checks |= APP_HANDLES_KEEPS_LAST_ERROR;
    }

    /* Last, because it takes stderr away for good. */
    if (check_close_std(out, err)) {
        checks |= APP_HANDLES_CLOSE_STD_STALE;
    }

    if (check_close_twice(err)) {
        checks |= APP_HANDLES_CLOSE_TWICE;
    }

    if (stack_balanced) {
        checks |= APP_HANDLES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
