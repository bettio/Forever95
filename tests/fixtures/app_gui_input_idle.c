/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WaitForInputIdle and VkKeyScanA, as REF's SHOTS uses them to type into a
 * program it starts. The program starts itself with "/child", which shows a
 * window and waits for its messages: WaitForInputIdle answers 0 once it
 * does, WAIT_TIMEOUT for a child that has not got there yet, and
 * WAIT_FAILED for a handle that names no process. VkKeyScanA names the key
 * and the Shift a US layout types each character with, -1 for none.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                               unsigned long dwMilliseconds);
__declspec(dllimport) short __stdcall VkKeyScanA(char ch);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_CLOSE 0x0010U
#define WM_DESTROY 0x0002U
#define WAIT_TIMEOUT 0x00000102UL
#define WAIT_FAILED 0xFFFFFFFFUL
#define CHILD_DELAY_MS 300UL

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();
    unsigned long i;

    for (; *line != '\0'; line++) {
        for (i = 0; word[i] != '\0' && line[i] == word[i]; i++) {
        }
        if (word[i] == '\0') {
            return 1;
        }
    }

    return 0;
}

/* The child: a while busy, then a window and its message loop. */
static void child(void)
{
    WNDCLASSA window_class;
    MSG message;

    Sleep(CHILD_DELAY_MS);
    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_IDLE_CHILD";
    RegisterClassA(&window_class);
    CreateWindowExA(0, "F95_IDLE_CHILD", "child", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 200,
                    120, 0, 0, GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}

void mainCRTStartup(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /child";
    unsigned long checks = 0;

    if (has_word("/child")) {
        child();
    }

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        unsigned long early = WaitForInputIdle(started.hProcess, 0);
        unsigned long idle = WaitForInputIdle(started.hProcess, 10000);

        if (early == WAIT_TIMEOUT && idle == 0 && FindWindowA("F95_IDLE_CHILD", 0) != 0) {
            checks |= APP_INPUT_IDLE_WAITED;
        }
        PostMessageA(FindWindowA("F95_IDLE_CHILD", 0), WM_CLOSE, 0, 0);
        WaitForSingleObject(started.hProcess, 5000);
        CloseHandle(started.hThread);
        CloseHandle(started.hProcess);
    }
    if (WaitForInputIdle((void *) 0x12340, 0) == WAIT_FAILED) {
        checks |= APP_INPUT_IDLE_BAD_HANDLE;
    }
    if (VkKeyScanA('a') == 0x41 && VkKeyScanA('A') == 0x141 && VkKeyScanA('!') == 0x131 &&
        VkKeyScanA('\\') == 0xDC && VkKeyScanA((char) 0x80) == -1) {
        checks |= APP_INPUT_IDLE_KEY_SCAN;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
