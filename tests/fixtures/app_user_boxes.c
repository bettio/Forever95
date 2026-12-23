/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * More message boxes than one program needs: six open at once, a thread each,
 * and each answered with its own button; then six programs, one after
 * another, ended with TerminateProcess while their box is open; and a box
 * after all that, which still opens and still answers.
 */

#include "app_support.h"

#define WM_COMMAND 0x0111U
#define MB_OKCANCEL 0x00000001U
#define IDOK 1
#define IDCANCEL 2

#define BOXES 6
#define STEP_MS 20UL
#define FIND_MS 2000UL
#define WAIT_MS 15000UL

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long place[8];
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   const STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClass, const char *lpWindow);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);

static void *output;
static char titles[BOXES][8];

static void report(const char *what, int right)
{
    app_report(output, what, right ? "yes" : "no");
}

/* The box with a title, once it is there; 0 if it does not come. */
static void *box_titled(const char *title)
{
    void *box = 0;

    for (unsigned long waited = 0; box == 0 && waited < FIND_MS; waited += STEP_MS) {
        Sleep(STEP_MS);
        box = FindWindowA(0, title);
    }

    return box;
}

static unsigned long __stdcall open_box(void *title)
{
    return (unsigned long) MessageBoxA(0, "Yes?", title, MB_OKCANCEL);
}

static void at_once(void)
{
    void *threads[BOXES];
    void *found[BOXES];
    unsigned long tid;
    unsigned long answer;
    int open = 0;
    int answered = 0;

    for (int index = 0; index < BOXES; index++) {
        titles[index][0] = 'b';
        titles[index][1] = 'o';
        titles[index][2] = 'x';
        titles[index][3] = (char) ('0' + index);
        threads[index] = CreateThread(0, 0, open_box, titles[index], 0, &tid);
    }
    for (int index = 0; index < BOXES; index++) {
        found[index] = box_titled(titles[index]);
        open += found[index] != 0;
    }
    for (int index = 0; index < BOXES; index++) {
        unsigned int button = index % 2 == 0 ? IDOK : IDCANCEL;

        if (found[index] != 0) {
            SendMessageA(found[index], WM_COMMAND, button, 0);
        }
        answer = 0;
        if (WaitForSingleObject(threads[index], WAIT_MS) == 0) {
            GetExitCodeThread(threads[index], &answer);
        }
        answered += answer == button;
        CloseHandle(threads[index]);
    }
    report("six open at once ", open == BOXES);
    report("each answered ", answered == BOXES);
}

static void ended_programs(void)
{
    static char command[] = "APP.EXE /child";
    static STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    int opened = 0;
    int left = 0;

    startup.cb = sizeof(startup);
    for (int index = 0; index < BOXES; index++) {
        if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
            continue;
        }
        opened += box_titled("child") != 0;
        TerminateProcess(child.hProcess, 1);
        WaitForSingleObject(child.hProcess, WAIT_MS);
        left += FindWindowA(0, "child") != 0;
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    report("six programs opened one ", opened == BOXES);
    report("one left behind ", left != 0);
}

static void after_all(void)
{
    unsigned long tid;
    unsigned long answer = 0;
    void *thread = CreateThread(0, 0, open_box, "last", 0, &tid);
    void *box = box_titled("last");

    if (box != 0) {
        SendMessageA(box, WM_COMMAND, IDOK, 0);
    }
    if (WaitForSingleObject(thread, WAIT_MS) == 0) {
        GetExitCodeThread(thread, &answer);
    }
    CloseHandle(thread);
    report("one more after them ", box != 0 && answer == IDOK);
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();

    while (*line != '\0') {
        if (*line++ == '/') {
            (void) open_box("child");
            ExitProcess(0);
        }
    }

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    at_once();
    ended_programs();
    after_all();

    ExitProcess(0);
}
