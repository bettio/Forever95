/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * FormatMessageA in REGEDIT's form and Q80SHL's (rgcalls): a string's
 * escapes and inserts, the system's texts, the program's own message table
 * (app_k32_format_message.rc), a buffer of the program's, and the last error
 * left alone when a message is made; and GetComputerNameA's answers for a
 * buffer large enough and too small. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall LocalFree(void *hMem);
__declspec(dllimport) unsigned long __stdcall FormatMessageA(unsigned long dwFlags,
                                                            const void *lpSource,
                                                            unsigned long dwMessageId,
                                                            unsigned long dwLanguageId,
                                                            char *lpBuffer, unsigned long nSize,
                                                            void *Arguments);
__declspec(dllimport) int __stdcall GetComputerNameA(char *lpBuffer, unsigned long *nSize);

#define FORMAT_MESSAGE_ALLOCATE_BUFFER 0x00000100UL
#define FORMAT_MESSAGE_IGNORE_INSERTS 0x00000200UL
#define FORMAT_MESSAGE_FROM_STRING 0x00000400UL
#define FORMAT_MESSAGE_FROM_HMODULE 0x00000800UL
#define FORMAT_MESSAGE_FROM_SYSTEM 0x00001000UL
#define FORMAT_MESSAGE_ARGUMENT_ARRAY 0x00002000UL
#define ERROR_BUFFER_OVERFLOW 111UL
#define ERROR_INSUFFICIENT_BUFFER 122UL
#define ERROR_MR_MID_NOT_FOUND 317UL
#define SENTINEL 0x5A5AUL
/* The default registry's name for this machine, and its length. */
#define COMPUTER_NAME "FOREVER95"
#define COMPUTER_NAME_LENGTH 9UL

static unsigned long before_call;
static int stack_balanced = 1;
static char big[301];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/*
 * One message into a block the call allocates, its arguments behind a
 * pointer to them as REGEDIT passes them: whether it says @p want, with the
 * last error left alone.
 */
static int allocated(unsigned long flags, const void *source, unsigned long id,
                     unsigned long *arguments, const char *want)
{
    char *buffer = 0;
    char *list = (char *) arguments;
    unsigned long answer;
    int right;

    SetLastError(SENTINEL);
    CALL(answer = FormatMessageA(flags | FORMAT_MESSAGE_ALLOCATE_BUFFER, source, id, 0,
                                 (char *) &buffer, 0, arguments != 0 ? &list : 0));
    right = buffer != 0 && answer == app_strlen(want) && app_text_equal(buffer, want) &&
            GetLastError() == SENTINEL;
    if (buffer != 0) {
        LocalFree(buffer);
    }
    return right;
}

static int from_string(const char *text, unsigned long *arguments, const char *want)
{
    return allocated(FORMAT_MESSAGE_FROM_STRING, text, 0, arguments, want);
}

/* REGEDIT's six forms and a long insert (80:476-484). */
static int strings_right(void)
{
    unsigned long arguments[2];
    unsigned long index;
    char want[303];

    arguments[0] = 0x1234;
    if (!from_string("A%1!08x!B", arguments, "A00001234B") ||
        !from_string("100%% sure", arguments, "100% sure") ||
        !from_string("x%ny", arguments, "x\r\ny") || !from_string("abc%0def", arguments, "abc")) {
        return 0;
    }
    arguments[0] = (unsigned long) "abc";
    if (!from_string("<%1>", arguments, "<abc>")) {
        return 0;
    }
    arguments[0] = (unsigned long) "one";
    arguments[1] = (unsigned long) "two";
    if (!from_string("%2-%1", arguments, "two-one")) {
        return 0;
    }
    for (index = 0; index < 300; index++) {
        big[index] = (char) ('a' + index % 26);
        want[index + 1] = big[index];
    }
    big[300] = '\0';
    want[0] = '[';
    want[301] = ']';
    want[302] = '\0';
    arguments[0] = (unsigned long) big;
    return from_string("[%1]", arguments, want);
}

static int system_text(unsigned long id, const char *want)
{
    return allocated(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, 0, id, 0, want);
}

/* Windows 95's texts for four errors (80:485-488). */
static int system_right(void)
{
    return system_text(2, "The system cannot find the file specified.\r\n") &&
           system_text(5, "Access is denied.\r\n") &&
           system_text(87, "The parameter is incorrect.\r\n") &&
           system_text(1400, "Invalid window handle.\r\n");
}

/* The program's own table, an ANSI and a Unicode entry, then the system's after it. */
static int module_right(void)
{
    unsigned long arguments[1];
    char buffer[16];
    unsigned long answer;

    arguments[0] = (unsigned long) "you";
    if (!allocated(FORMAT_MESSAGE_FROM_HMODULE, 0, 100, arguments, "Hi you.") ||
        !allocated(FORMAT_MESSAGE_FROM_HMODULE, 0, 101, arguments, "Wide you") ||
        !allocated(FORMAT_MESSAGE_FROM_HMODULE, 0, 200, 0, "Two hundreds") ||
        !allocated(FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_FROM_SYSTEM |
                       FORMAT_MESSAGE_IGNORE_INSERTS,
                   0, 5, 0, "Access is denied.\r\n")) {
        return 0;
    }
    SetLastError(SENTINEL);
    CALL(answer = FormatMessageA(FORMAT_MESSAGE_FROM_HMODULE, 0, 150, 0, buffer, sizeof(buffer),
                                 0));
    return answer == 0 && GetLastError() == ERROR_MR_MID_NOT_FOUND;
}

/* The program's buffer: one that fits takes it, one a byte short takes nothing. */
static int buffer_right(void)
{
    unsigned long arguments[1];
    char buffer[16];
    unsigned long answer;
    int fits;

    arguments[0] = 7;
    app_fill(buffer, 'Z', sizeof(buffer));
    SetLastError(SENTINEL);
    CALL(answer = FormatMessageA(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY,
                                 "n=%1!d!", 0, 0, buffer, 4, arguments));
    fits = answer == 3 && app_text_equal(buffer, "n=7") && GetLastError() == SENTINEL;
    app_fill(buffer, 'Z', sizeof(buffer));
    CALL(answer = FormatMessageA(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY,
                                 "n=%1!d!", 0, 0, buffer, 3, arguments));
    if (!fits || answer != 0 || GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        return 0;
    }
    SetLastError(SENTINEL);
    CALL(answer = FormatMessageA(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_IGNORE_INSERTS,
                                 "<%1!s!%%>", 0, 0, buffer, sizeof(buffer), 0));
    return answer == 8 && app_text_equal(buffer, "<%1!s!%>") && GetLastError() == SENTINEL;
}

/*
 * As Q80SHL's gcn (80:489-491): room for the name and its NUL takes both and
 * the name's length, the last error left alone; less is refused with
 * ERROR_BUFFER_OVERFLOW, nothing written and the size left as it was.
 */
static int computer_right(void)
{
    char buffer[20];
    unsigned long size = 16;
    int answer;
    int fits;

    app_fill(buffer, 'Z', sizeof(buffer));
    SetLastError(SENTINEL);
    CALL(answer = GetComputerNameA(buffer, &size));
    fits = answer && size == COMPUTER_NAME_LENGTH && app_text_equal(buffer, COMPUTER_NAME) &&
           buffer[COMPUTER_NAME_LENGTH + 1] == 'Z' && GetLastError() == SENTINEL;
    size = COMPUTER_NAME_LENGTH + 1;
    CALL(answer = GetComputerNameA(buffer, &size));
    fits = fits && answer && size == COMPUTER_NAME_LENGTH;
    app_fill(buffer, 'Z', sizeof(buffer));
    size = COMPUTER_NAME_LENGTH;
    CALL(answer = GetComputerNameA(buffer, &size));
    fits = fits && !answer && size == COMPUTER_NAME_LENGTH &&
           GetLastError() == ERROR_BUFFER_OVERFLOW && app_all_bytes_are(buffer, 'Z', sizeof(buffer));
    size = 0;
    SetLastError(SENTINEL);
    CALL(answer = GetComputerNameA(buffer, &size));
    return fits && !answer && size == 0 && GetLastError() == ERROR_BUFFER_OVERFLOW &&
           app_all_bytes_are(buffer, 'Z', sizeof(buffer));
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (strings_right()) {
        checks |= APP_FORMAT_STRING;
    }
    if (system_right()) {
        checks |= APP_FORMAT_SYSTEM;
    }
    if (module_right()) {
        checks |= APP_FORMAT_MODULE;
    }
    if (buffer_right()) {
        checks |= APP_FORMAT_BUFFER;
    }
    if (computer_right()) {
        checks |= APP_FORMAT_COMPUTER;
    }
    if (stack_balanced) {
        checks |= APP_FORMAT_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
