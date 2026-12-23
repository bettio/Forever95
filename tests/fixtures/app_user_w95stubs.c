/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The wide-call program: USER32's calls that Windows 95 exports only as
 * failing stubs, each called once, with a buffer it could write where it takes
 * one, and with a window and a template that the narrow call would work on.
 * Each must answer 0, leave ERROR_CALL_NOT_IMPLEMENTED, write nothing, and
 * remove what Windows 95's stub removes: its arguments, or none for wsprintfW,
 * whose caller takes them. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall LoadStringW(unsigned long, unsigned int, unsigned short *, int);
__declspec(dllimport) int __cdecl wsprintfW(unsigned short *, const unsigned short *, ...);
__declspec(dllimport) int __stdcall GetWindowTextW(void *, unsigned short *, int);
__declspec(dllimport) int __stdcall GetWindowTextLengthW(void *);
__declspec(dllimport) int __stdcall SetWindowTextW(void *, const unsigned short *);
__declspec(dllimport) int __stdcall SetDlgItemTextW(void *, int, const unsigned short *);
__declspec(dllimport) long __stdcall SendMessageW(void *, unsigned int, unsigned int, long);
__declspec(dllimport) int __stdcall DialogBoxParamW(void *, const unsigned short *, void *, void *,
                                                    long);
__declspec(dllimport) void *__stdcall CreateDialogParamW(void *, const unsigned short *, void *,
                                                         void *, long);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long, const char *, const char *,
                                                      unsigned long, int, int, int, int, void *,
                                                      void *, void *, void *);
__declspec(dllimport) int __stdcall GetWindowTextA(void *, char *, int);
__declspec(dllimport) int __stdcall DestroyWindow(void *);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define UNTOUCHED_ERROR 0x20005A5AUL
#define SENTINEL 0xA5A5U
#define BUFFER_CHARS 32
#define WM_GETTEXTLENGTH 0x000EU

static unsigned short buffer[BUFFER_CHARS];
static const unsigned short format[] = {'%', 'd', ' ', '%', 'd', 0};
static const unsigned short new_text[] = {'N', 'e', 'w', 0};
static char kept_text[BUFFER_CHARS];
static void *window;
static unsigned long before_call;
static int stack_balanced = 1;
static int answers_right = 1;
static int errors_right = 1;
static int written_nothing = 1;

static void arm(void)
{
    for (int index = 0; index < BUFFER_CHARS; index++) {
        buffer[index] = SENTINEL;
    }
}

static int untouched(void)
{
    for (int index = 0; index < BUFFER_CHARS; index++) {
        if (buffer[index] != SENTINEL) {
            return 0;
        }
    }
    return 1;
}

/* Each call must set the error, balance the stack and leave the buffer as it was. */
#define STUB(expression)                                                                           \
    do {                                                                                           \
        int answer;                                                                                \
        arm();                                                                                     \
        SetLastError(UNTOUCHED_ERROR);                                                             \
        before_call = app_stack_pointer();                                                         \
        answer = (expression);                                                                     \
        stack_balanced = stack_balanced && before_call == app_stack_pointer();                     \
        answers_right = answers_right && answer == 0;                                              \
        errors_right = errors_right && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;               \
        written_nothing = written_nothing && untouched();                                          \
    } while (0)

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    window = CreateWindowExA(0, "STATIC", "Old", 0, 0, 0, 40, 20, 0, 0, 0, 0);

    STUB(LoadStringW(0, 1, buffer, BUFFER_CHARS));
    STUB(wsprintfW(buffer, format, 12, 34));
    STUB(GetWindowTextW(window, buffer, BUFFER_CHARS));
    STUB(GetWindowTextLengthW(window));
    STUB(SetWindowTextW(window, new_text));
    STUB(SetDlgItemTextW(window, 1, new_text));
    STUB((int) SendMessageW(window, WM_GETTEXTLENGTH, 0, 0));
    STUB(DialogBoxParamW(0, new_text, window, 0, 0));
    STUB(CreateDialogParamW(0, new_text, window, 0, 0) != 0);

    /* The window is there, and still has the text it was made with. */
    if (GetWindowTextA(window, kept_text, BUFFER_CHARS) != 3 || kept_text[0] != 'O') {
        written_nothing = 0;
    }
    DestroyWindow(window);

    if (answers_right) {
        checks |= APP_U32STUBS_ANSWERS;
    }
    if (errors_right) {
        checks |= APP_U32STUBS_ERRORS;
    }
    if (written_nothing) {
        checks |= APP_U32STUBS_UNWRITTEN;
    }
    if (stack_balanced) {
        checks |= APP_U32STUBS_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
