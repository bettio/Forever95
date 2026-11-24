/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WM_COPYDATA between processes, as a tray program is sent its notification
 * icons: the program shows a window, then starts itself with "/sender",
 * which finds that window and sends it a COPYDATASTRUCT naming 96 bytes. The
 * window reads dwData, cbData and every byte through its own lpData, and
 * answers with a value made from them, which the sender sees as SendMessageA's
 * answer; it exits 1 when that answer came back. A send naming more than a
 * send carries answers 0 (PROVISIONAL). Each part reports in its exit status
 * (ADR-029).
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
    unsigned long dwData;
    unsigned long cbData;
    void *lpData;
} COPYDATASTRUCT;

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
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);

#define WS_POPUP 0x80000000UL
#define PM_REMOVE 0x0001U
#define WM_COPYDATA 0x004AU
#define WAIT_TIMEOUT 0x00000102UL
#define TRAY_DATA 1UL
#define DATA_BYTES 96UL
#define TOO_MANY_BYTES 4096UL
#define ANSWER_BASE 0x00C0DE00UL

static const char class_name[] = "F95_COPYDATA";
/* The sender in the right place in the window's process, which reads it from its own copy. */
static void *sender_window;
static int copy_seen;
static int copy_whole;

/* What the bytes add up to, the answer the window makes from them. */
static unsigned long sum_of(const unsigned char *bytes, unsigned long count)
{
    unsigned long sum = 0;

    for (unsigned long index = 0; index < count; index++) {
        sum += bytes[index];
    }

    return sum;
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_COPYDATA) {
        const COPYDATASTRUCT *copy = (const COPYDATASTRUCT *) lparam;
        const unsigned char *bytes = (const unsigned char *) copy->lpData;
        int whole = copy->dwData == TRAY_DATA && copy->cbData == DATA_BYTES;

        for (unsigned long index = 0; whole && index < DATA_BYTES; index++) {
            whole = bytes[index] == (unsigned char) (index * 3U + 1U);
        }
        copy_seen = 1;
        copy_whole = whole;
        sender_window = (void *) wparam;

        return (long) (ANSWER_BASE + (whole ? sum_of(bytes, DATA_BYTES) & 0xFFUL : 0));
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

/* The sending part: the window found, the bytes sent, the answer checked. */
static void sender(void)
{
    static unsigned char data[DATA_BYTES];
    static unsigned char too_many[TOO_MANY_BYTES];
    COPYDATASTRUCT copy;
    void *window = FindWindowA(class_name, "host");
    unsigned long expected = ANSWER_BASE;

    for (unsigned long index = 0; index < DATA_BYTES; index++) {
        data[index] = (unsigned char) (index * 3U + 1U);
    }
    expected += sum_of(data, DATA_BYTES) & 0xFFUL;

    copy.dwData = TRAY_DATA;
    copy.cbData = DATA_BYTES;
    copy.lpData = data;

    long answer = window != 0 ? SendMessageA(window, WM_COPYDATA, 0x1234, (long) &copy) : 0;

    copy.cbData = TOO_MANY_BYTES;
    copy.lpData = too_many;

    long refused = window != 0 ? SendMessageA(window, WM_COPYDATA, 0x1234, (long) &copy) : 1;

    ExitProcess((unsigned long) answer == expected && refused == 0 ? 1U : 2U);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /sender";
    unsigned long checks = 0;
    unsigned long code = 0;

    if (has_word("/sender")) {
        sender();
    }

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = class_name;
    RegisterClassA(&window_class);

    void *host = CreateWindowExA(0, class_name, "host", WS_POPUP, 0, 0, 10, 10, 0, 0,
                                 GetModuleHandleA(0), 0);

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (host != 0 &&
        CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        MSG message;

        /* The window answers the sends as they come, until the sender has ended. */
        while (WaitForSingleObject(started.hProcess, 10) == WAIT_TIMEOUT) {
            while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
        }
        GetExitCodeProcess(started.hProcess, &code);
        CloseHandle(started.hThread);
        CloseHandle(started.hProcess);
    }

    if (copy_seen && copy_whole && sender_window == (void *) 0x1234) {
        checks |= APP_COPYDATA_READ;
    }
    if (code == 1) {
        checks |= APP_COPYDATA_ANSWERED;
    }

    DestroyWindow(host);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
