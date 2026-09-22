/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG15 environment program. It checks that its block is exactly the one
 * every process starts with, looks variables up the ways a program can, then
 * changes its own block in place and looks again. Run twice in one boot, the
 * second run finding the block untouched is what shows each process has its
 * own. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) char *__stdcall GetEnvironmentStrings(void);
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableA(const char *lpName,
                                                                      char *lpBuffer,
                                                                      unsigned long nSize);
__declspec(dllimport) int __stdcall FreeEnvironmentStringsA(char *lpszEnvironmentBlock);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_ENVVAR_NOT_FOUND 203
#define ERROR_NOACCESS 998

/* A code no entry point sets, so an error that was not set shows. */
#define UNTOUCHED_ERROR 0x20005A5AUL

/* Nothing is mapped in the first 4 MiB of a program's view, nor above 3 GiB. */
#define BAD_NAME ((const char *) 0x00001000)
#define BAD_BUFFER ((char *) 0xC0000000)

/* Every process starts with this block, the empty entry that ends it included. */
static const char initial_block[] = "PATH=C:\\\0"
                                    "TEMP=C:\\TEMP\0"
                                    "COMSPEC=C:\\WINDOWS\\COMMAND.COM\0";

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    char buffer[64];
    char *block;
    unsigned long result;
    unsigned long error;
    int freed;

    CALL(block = GetEnvironmentStrings());

    if (block != 0 && app_bytes_equal(block, initial_block, sizeof(initial_block))) {
        checks |= APP_ENV_PRISTINE;
    }

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("PATH", buffer, sizeof(buffer)));
    if (result == 3 && app_text_equal(buffer, "C:\\")) {
        checks |= APP_ENV_FOUND;
    }

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("comSpec", buffer, sizeof(buffer)));
    if (result == 22 && app_text_equal(buffer, "C:\\WINDOWS\\COMMAND.COM")) {
        checks |= APP_ENV_ANY_CASE;
    }

    /* "C:\TEMP" is seven characters; four bytes hold none of it. */
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("TEMP", buffer, 4));
    if (result == 8 && app_all_bytes_are(buffer, 'X', sizeof(buffer))) {
        checks |= APP_ENV_TOO_SMALL;
    }

    CALL(result = GetEnvironmentVariableA("TEMP", 0, 0));
    if (result == 8) {
        checks |= APP_ENV_SIZE_QUERY;
    }

    SetLastError(UNTOUCHED_ERROR);
    CALL(result = GetEnvironmentVariableA("W95T_NO_SUCH_VAR", buffer, sizeof(buffer)));
    CALL(error = GetLastError());
    if (result == 0 && error == ERROR_ENVVAR_NOT_FOUND) {
        checks |= APP_ENV_MISSING;
    }

    /* "PATHX" is not PATH, and "PAT" is not either. */
    CALL(result = GetEnvironmentVariableA("PATHX", buffer, sizeof(buffer)));
    if (result == 0) {
        CALL(result = GetEnvironmentVariableA("PAT", buffer, sizeof(buffer)));
        if (result == 0) {
            checks |= APP_ENV_WHOLE_NAME;
        }
    }

    SetLastError(UNTOUCHED_ERROR);
    CALL(result = GetEnvironmentVariableA(BAD_NAME, buffer, sizeof(buffer)));
    CALL(error = GetLastError());
    if (result == 0 && error == ERROR_NOACCESS) {
        SetLastError(UNTOUCHED_ERROR);
        CALL(result = GetEnvironmentVariableA("PATH", BAD_BUFFER, sizeof(buffer)));
        CALL(error = GetLastError());
        if (result == 0 && error == ERROR_NOACCESS) {
            checks |= APP_ENV_BAD_POINTERS;
        }
    }

    CALL(freed = FreeEnvironmentStringsA(block));
    if (freed != 0) {
        checks |= APP_ENV_FREED;
    }

    /* The block is the process's own to change, and the lookup reads it. */
    if (block != 0 && block[5] == 'C') {
        block[5] = 'D';
        app_fill(buffer, 'X', sizeof(buffer));
        CALL(result = GetEnvironmentVariableA("PATH", buffer, sizeof(buffer)));
        if (result == 3 && app_text_equal(buffer, "D:\\")) {
            checks |= APP_ENV_IN_PLACE;
        }
    }

    if (stack_balanced) {
        checks |= APP_ENV_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
