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
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName, const char *lpValue);

#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_INVALID_PARAMETER 87
#define ERROR_ENVVAR_NOT_FOUND 203
#define ERROR_NOACCESS 998

/* A code no entry point sets, so an error that was not set shows. */
#define UNTOUCHED_ERROR 0x20005A5AUL

/* Nothing is mapped in the first 4 MiB of a program's view, nor above 3 GiB. */
#define BAD_NAME ((const char *) 0x00001000)
#define BAD_BUFFER ((char *) 0xC0000000)

/* Every process starts with this block, the empty entry that ends it included. */
static const char initial_block[] = "TMP=C:\\WINDOWS\\TEMP\0"
                                    "TEMP=C:\\WINDOWS\\TEMP\0"
                                    "PROMPT=$p$g\0"
                                    "winbootdir=C:\\WINDOWS\0"
                                    "PATH=C:\\WINDOWS;C:\\WINDOWS\\COMMAND\0"
                                    "COMSPEC=C:\\WINDOWS\\COMMAND.COM\0"
                                    "windir=C:\\WINDOWS\0";

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Whether an entry of the block starts with text. */
static int block_has(const char *block, const char *text)
{
    unsigned long length = app_strlen(text);

    while (*block != '\0') {
        if (app_bytes_equal(block, text, length)) {
            return 1;
        }
        block += app_strlen(block) + 1;
    }

    return 0;
}

static unsigned long block_size(const char *block)
{
    const char *at = block;

    while (*at != '\0') {
        at += app_strlen(at) + 1;
    }

    return (unsigned long) (at - block) + 1;
}

/*
 * Q17HEAP's answers: a new variable is found under any case; set again in
 * another case it keeps its first spelling; the block GetEnvironmentStrings
 * gave out earlier is the one that changes.
 */
static int check_set(char *block)
{
    char buffer[16];
    unsigned long result;
    int set[3];
    char *again;

    CALL(set[0] = SetEnvironmentVariableA("F95VAR", "one"));
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("f95var", buffer, sizeof(buffer)));
    if (!set[0] || result != 3 || !app_text_equal(buffer, "one") || !block_has(block, "F95VAR=one")) {
        return 0;
    }

    CALL(set[1] = SetEnvironmentVariableA("f95var", "two"));
    CALL(set[2] = SetEnvironmentVariableA("TMP", "E:\\"));
    CALL(again = GetEnvironmentStrings());
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("F95VAR", buffer, sizeof(buffer)));

    /* TMP was the first entry, and it still is. */
    return set[1] && set[2] && again == block && result == 3 && app_text_equal(buffer, "two") &&
           block_has(block, "F95VAR=two") && !block_has(block, "f95var") &&
           app_bytes_equal(block, "TMP=E:\\", 8);
}

/* An empty value removes a variable as NULL does; an empty name changes nothing. */
static int check_delete(char *block)
{
    char buffer[16];
    unsigned long result;
    unsigned long error;
    unsigned long size_before;
    int set[4];

    CALL(set[0] = SetEnvironmentVariableA("F95VAR", ""));
    SetLastError(UNTOUCHED_ERROR);
    CALL(result = GetEnvironmentVariableA("F95VAR", buffer, sizeof(buffer)));
    CALL(error = GetLastError());
    if (!set[0] || result != 0 || error != ERROR_ENVVAR_NOT_FOUND || block_has(block, "F95VAR")) {
        return 0;
    }

    CALL(set[1] = SetEnvironmentVariableA("F95GONE", "x"));
    CALL(set[2] = SetEnvironmentVariableA("F95GONE", 0));
    CALL(set[3] = SetEnvironmentVariableA("F95NEVER", 0));
    size_before = block_size(block);
    SetLastError(UNTOUCHED_ERROR);
    CALL(result = SetEnvironmentVariableA("", "v"));
    CALL(error = GetLastError());

    return set[1] && set[2] && set[3] && !block_has(block, "F95GONE") && result &&
           error == UNTOUCHED_ERROR && block_size(block) == size_before;
}

/* Larger than the whole block; static, as a page of stack would need a probe. */
static char large[4096];

static int check_set_refusals(char *block)
{
    unsigned long size_before = block_size(block);
    unsigned long error[4];
    int set[4];

    app_fill(large, 'L', sizeof(large) - 1);
    large[sizeof(large) - 1] = '\0';

    SetLastError(UNTOUCHED_ERROR);
    CALL(set[0] = SetEnvironmentVariableA(0, "x"));
    CALL(error[0] = GetLastError());
    CALL(set[1] = SetEnvironmentVariableA(BAD_NAME, "x"));
    CALL(error[1] = GetLastError());
    CALL(set[2] = SetEnvironmentVariableA("F95BAD", BAD_NAME));
    CALL(error[2] = GetLastError());
    CALL(set[3] = SetEnvironmentVariableA("F95LARGE", large));
    CALL(error[3] = GetLastError());

    return !set[0] && error[0] == ERROR_INVALID_PARAMETER && !set[1] && error[1] == ERROR_NOACCESS &&
           !set[2] && error[2] == ERROR_NOACCESS && !set[3] && error[3] == ERROR_NOT_ENOUGH_MEMORY &&
           block_size(block) == size_before && !block_has(block, "F95");
}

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
    if (result == 29 && app_text_equal(buffer, "C:\\WINDOWS;C:\\WINDOWS\\COMMAND")) {
        checks |= APP_ENV_FOUND;
    }

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("comSpec", buffer, sizeof(buffer)));
    if (result == 22 && app_text_equal(buffer, "C:\\WINDOWS\\COMMAND.COM")) {
        checks |= APP_ENV_ANY_CASE;
    }

    /* "C:\WINDOWS\TEMP" is fifteen characters; four bytes hold none of it. */
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result = GetEnvironmentVariableA("TEMP", buffer, 4));
    if (result == 16 && app_all_bytes_are(buffer, 'X', sizeof(buffer))) {
        checks |= APP_ENV_TOO_SMALL;
    }

    CALL(result = GetEnvironmentVariableA("TEMP", 0, 0));
    if (result == 16) {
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
    if (block != 0 && block[4] == 'C') {
        block[4] = 'D';
        app_fill(buffer, 'X', sizeof(buffer));
        CALL(result = GetEnvironmentVariableA("TMP", buffer, sizeof(buffer)));
        if (result == 15 && app_text_equal(buffer, "D:\\WINDOWS\\TEMP")) {
            checks |= APP_ENV_IN_PLACE;
        }
    }

    if (check_set(block)) {
        checks |= APP_ENV_SET;
    }
    if (check_delete(block)) {
        checks |= APP_ENV_DELETE;
    }
    if (check_set_refusals(block)) {
        checks |= APP_ENV_SET_REFUSALS;
    }

    if (stack_balanced) {
        checks |= APP_ENV_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
