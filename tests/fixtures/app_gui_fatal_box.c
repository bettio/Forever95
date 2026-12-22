/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * FatalAppExitA as another program sees it. The program starts itself with
 * "/fatal", which calls it: a box titled "Program Error" comes up with the
 * words given and one button, Close, and the program ends once that is
 * pressed. Started with "/quiet" it asks for no such boxes first and ends at
 * once. Both end with the exit code Windows 95's KERNEL32 gives them. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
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

__declspec(dllimport) void __stdcall FatalAppExitA(unsigned int uAction, const char *lpMessageText);
__declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int uMode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);

#define SEM_NOGPFAULTERRORBOX 0x0002U
#define GW_HWNDNEXT 2
#define GW_CHILD 5
#define VK_RETURN 0x0D
#define SCAN_RETURN 0x1C
#define KEYEVENTF_KEYUP 0x0002UL
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define FATAL_EXIT_CODE 0xFFFFFFFFUL
#define LAST_WORDS "no room for the map"

static int has_word(const char *line, const char *word)
{
    unsigned long length = app_strlen(word);

    for (; *line != '\0'; line++) {
        if (app_bytes_equal(line, word, length)) {
            return 1;
        }
        if (app_strlen(line) <= length) {
            return 0;
        }
    }

    return 0;
}

static int text_is(void *window, const char *expected)
{
    char text[64];

    return GetWindowTextA(window, text, sizeof(text)) == (int) app_strlen(expected) &&
           app_bytes_equal(text, expected, app_strlen(expected) + 1);
}

/* One button, Close, and the words the program gave. */
static int box_right(void *box)
{
    int buttons = 0;
    int close = 0;
    int words = 0;
    void *control;

    for (control = GetWindow(box, GW_CHILD); control != 0;
         control = GetWindow(control, GW_HWNDNEXT)) {
        char name[16];

        GetClassNameA(control, name, sizeof(name));
        if (app_bytes_equal(name, "Button", sizeof("Button"))) {
            buttons++;
            close = close || text_is(control, "Close") || text_is(control, "&Close");
        }
        words = words || text_is(control, LAST_WORDS);
    }

    return buttons == 1 && close && words;
}

static int started(const char *word, PROCESS_INFORMATION *process)
{
    static char command[32];
    STARTUPINFOA startup;
    unsigned long at = 0;
    const char *part;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    for (part = "APP.EXE "; *part != '\0'; part++) {
        command[at++] = *part;
    }
    for (part = word; *part != '\0'; part++) {
        command[at++] = *part;
    }
    command[at] = '\0';

    return CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, process);
}

static int ended_so(PROCESS_INFORMATION *process)
{
    unsigned long code = 0;
    int ended = WaitForSingleObject(process->hProcess, WAIT_MS) == 0 &&
                GetExitCodeProcess(process->hProcess, &code) && code == FATAL_EXIT_CODE;

    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);

    return ended;
}

void mainCRTStartup(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    unsigned long waited;
    void *box = 0;

    if (has_word(GetCommandLineA(), "/quiet")) {
        SetErrorMode(SEM_NOGPFAULTERRORBOX);
        FatalAppExitA(0, LAST_WORDS);
        ExitProcess(1);
    }
    if (has_word(GetCommandLineA(), "/fatal")) {
        FatalAppExitA(0, LAST_WORDS);
        ExitProcess(1);
    }

    if (started("/fatal", &process)) {
        for (waited = 0; waited < WAIT_MS && box == 0; waited += POLL_MS) {
            Sleep(POLL_MS);
            box = FindWindowA(0, "Program Error");
        }
        /* The box is made before its controls are. */
        Sleep(10 * POLL_MS);
        if (box != 0 && box_right(box) && WaitForSingleObject(process.hProcess, 0) != 0) {
            checks |= APP_GUI_FATAL_BOX;
        }
        keybd_event(VK_RETURN, SCAN_RETURN, 0, 0);
        keybd_event(VK_RETURN, SCAN_RETURN, KEYEVENTF_KEYUP, 0);
        if (ended_so(&process)) {
            checks |= APP_GUI_FATAL_CLOSED;
        }
    }
    if (started("/quiet", &process) && ended_so(&process) && FindWindowA(0, "Program Error") == 0) {
        checks |= APP_GUI_FATAL_QUIET;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
