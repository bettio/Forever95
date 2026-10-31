/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The USER32 strings program: CharNextA and CharPrevA, RegisterWindowMessageA
 * as Notepad and Q25NLS ask it, and wsprintfA, whose caller takes the
 * arguments off the stack again, beside wvsprintfA with a list of its own.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) char *__stdcall CharNextA(const char *lpsz);
__declspec(dllimport) char *__stdcall CharPrevA(const char *lpszStart, const char *lpszCurrent);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall wvsprintfA(char *lpOutput, const char *lpFmt,
                                               const unsigned long *arglist);
__declspec(dllimport) int __cdecl wsprintfA(char *lpOutput, const char *lpFmt, ...);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_INVALID_PARAMETER 87UL

/* A code no entry point sets, so an error that was set shows. */
#define UNTOUCHED_ERROR 0x20005A5AUL

/* Nothing is mapped in the first 4 MiB of a program's view. */
#define BAD_POINTER ((const char *) 0x00001000)

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char buffer[1100];

static int check_char_steps(void)
{
    static const char text[] = "ab";
    char *step[5];

    CALL(step[0] = CharNextA(text));
    CALL(step[1] = CharNextA(text + 2));
    CALL(step[2] = CharPrevA(text, text));
    CALL(step[3] = CharPrevA(text, text + 2));
    CALL(step[4] = CharNextA(BAD_POINTER));

    return step[0] == text + 1 && step[1] == text + 2 && step[2] == text && step[3] == text + 1 &&
           step[4] == BAD_POINTER;
}

static int check_message_names(void)
{
    unsigned int number[5];
    unsigned long error[2];

    CALL(number[0] = RegisterWindowMessageA("commdlg_FindReplace"));
    CALL(number[1] = RegisterWindowMessageA("COMMDLG_findreplace"));
    CALL(number[2] = RegisterWindowMessageA("forever95_other"));
    CALL(number[3] = RegisterWindowMessageA(""));
    CALL(error[0] = GetLastError());
    CALL(number[4] = RegisterWindowMessageA(BAD_POINTER));
    CALL(error[1] = GetLastError());
    SetLastError(UNTOUCHED_ERROR);

    return number[0] >= 0xC000 && number[0] <= 0xFFFF && number[1] == number[0] &&
           number[2] > number[0] && number[3] == 0 && error[0] == UNTOUCHED_ERROR &&
           number[4] == 0 && error[1] == ERROR_INVALID_PARAMETER;
}

static int check_wsprintf(void)
{
    int length[3];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(length[0] = wsprintfA(buffer, "%s %d:%02d %c%x", "Time", 1, 5, 'P', 255));
    int simple = length[0] == 13 && app_text_equal(buffer, "Time 1:05 Pff");

    CALL(length[1] = wsprintfA(buffer, "%5d|%-5s|%#X", -42, "ab", 255));
    int fields = length[1] == 16 && app_text_equal(buffer, "  -42|ab   |0XFF");

    CALL(length[2] = wsprintfA(buffer, "%1100d", 1));
    return simple && fields && length[2] == 1024 && buffer[0] == '1' && buffer[1023] == ' ' &&
           buffer[1024] == '\0' && buffer[1025] == 'X';
}

static int check_wvsprintf(void)
{
    unsigned long list[3];
    int length;

    list[0] = (unsigned long) "Notepad";
    list[1] = 7;
    list[2] = 0x41;
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(length = wvsprintfA(buffer, "%s/%u/%c", list));

    return length == 11 && app_text_equal(buffer, "Notepad/7/A");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long error;

    SetLastError(UNTOUCHED_ERROR);

    if (check_char_steps()) {
        checks |= APP_USER_STRINGS_CHAR_STEPS;
    }
    if (check_message_names()) {
        checks |= APP_USER_STRINGS_MESSAGE_NAMES;
    }
    if (check_wsprintf()) {
        checks |= APP_USER_STRINGS_WSPRINTF;
    }
    if (check_wvsprintf()) {
        checks |= APP_USER_STRINGS_WVSPRINTF;
    }

    CALL(error = GetLastError());
    if (error == UNTOUCHED_ERROR) {
        checks |= APP_USER_STRINGS_LAST_ERROR;
    }
    if (stack_balanced) {
        checks |= APP_USER_STRINGS_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
