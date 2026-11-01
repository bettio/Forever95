/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The common dialogs program: Notepad's six COMDLG32 calls. Open, Save As and
 * Page Setup are cancelled with no error, which is what keeps Notepad from
 * asking again; a Find structure that names no owner gets no box; and
 * GetFileTitleA reads a path as Windows 95 did. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall GetOpenFileNameA(void *lpofn);
__declspec(dllimport) int __stdcall GetSaveFileNameA(void *lpofn);
__declspec(dllimport) int __stdcall PageSetupDlgA(void *lppsd);
__declspec(dllimport) void *__stdcall FindTextA(void *lpfr);
__declspec(dllimport) unsigned long __stdcall CommDlgExtendedError(void);
__declspec(dllimport) short __stdcall GetFileTitleA(const char *lpszFile, char *lpszTitle,
                                                    unsigned short cbBuf);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long structure[32];

static int check_cancelled(void)
{
    int answer[3];
    unsigned long error[3];

    app_fill(structure, 0, sizeof(structure));
    structure[0] = 76;
    CALL(answer[0] = GetOpenFileNameA(structure));
    CALL(error[0] = CommDlgExtendedError());
    CALL(answer[1] = GetSaveFileNameA(structure));
    CALL(error[1] = CommDlgExtendedError());
    structure[0] = 84;
    CALL(answer[2] = PageSetupDlgA(structure));
    CALL(error[2] = CommDlgExtendedError());

    return !answer[0] && !answer[1] && !answer[2] && error[0] == 0 && error[1] == 0 &&
           error[2] == 0;
}

static int check_find(void)
{
    void *box;
    unsigned long error;

    app_fill(structure, 0, sizeof(structure));
    structure[0] = 40;
    CALL(box = FindTextA(structure));
    CALL(error = CommDlgExtendedError());

    return box == 0 && error == 0;
}

static int check_title(void)
{
    char title[16];
    short answer[4];

    app_fill(title, 'X', sizeof(title));
    CALL(answer[0] = GetFileTitleA("C:\\DIR\\FILE.TXT", title, sizeof(title)));
    int copied = answer[0] == 0 && app_text_equal(title, "FILE.TXT");

    app_fill(title, 'X', sizeof(title));
    CALL(answer[1] = GetFileTitleA("C:\\DIR\\FILE.TXT", title, 4));
    CALL(answer[2] = GetFileTitleA("C:\\DIR\\", title, sizeof(title)));
    CALL(answer[3] = GetFileTitleA("C:\\DIR\\FILE.TXT", 0, 0));

    return copied && answer[1] == 9 && title[0] == 'X' && answer[2] == -1 && answer[3] == 9;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;

    if (check_cancelled()) {
        bits |= APP_COMDLG_CANCELLED;
    }
    if (check_find()) {
        bits |= APP_COMDLG_FIND;
    }
    if (check_title()) {
        bits |= APP_COMDLG_TITLE;
    }
    if (stack_balanced) {
        bits |= APP_COMDLG_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
