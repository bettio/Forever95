/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window given the foreground back by another process, raised over that
 * process's window, is repainted where it was covered: the program shows a
 * red window, active, and starts itself with "/child", which shows a green
 * window over part of it without the activation, activates another of its
 * own elsewhere and destroys it. The foreground goes back to the red window,
 * which is raised over the green one; once its own queue has run, the screen
 * shows red where the green window lay over it. The two tell each other
 * through events the program makes and the child opens by name with
 * OpenEventA. It reports through its exit status (ADR-029).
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

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall OpenEventA(unsigned long dwDesiredAccess, int bInheritHandle,
                                                 const char *lpName);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);

#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define SW_SHOW 5
#define SW_SHOWNOACTIVATE 4
#define PM_REMOVE 0x0001U
#define RED 0x000000FFUL
#define GREEN 0x0000FF00UL
#define WAIT_MS 30000UL

#define EVENT_ALL_ACCESS 0x001F0003UL
#define DONE_EVENT "F95_RAISE_DONE"
#define READ_EVENT "F95_RAISE_READ"

static unsigned long checks;

static long __stdcall plain_proc(void *window, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();

    for (; *line != 0; line++) {
        int index = 0;

        while (word[index] != 0 && line[index] == word[index]) {
            index++;
        }
        if (word[index] == 0) {
            return 1;
        }
    }

    return 0;
}

static void register_class(const char *name, unsigned long colour)
{
    WNDCLASSA window_class = {0, (void *) plain_proc, 0, 0, 0, 0, 0, 0, 0, 0};

    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(colour);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/* The thread's queue run for @p ms, or until @p until is set. */
static void pump(void *until, unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (until != 0 && WaitForSingleObject(until, 0) == 0) {
            return;
        }
        Sleep(20);
    } while (GetTickCount() - start < ms);
}

/*
 * The child: a green window over the middle of the red one, shown without
 * the activation; another, elsewhere, activated, then destroyed, which gives
 * the foreground back to the red window, the one active before.
 */
static void run_child(void)
{
    void *done = OpenEventA(EVENT_ALL_ACCESS, 0, DONE_EVENT);
    void *read = OpenEventA(EVENT_ALL_ACCESS, 0, READ_EVENT);
    void *over;
    void *elsewhere;

    register_class("F95_GREEN", GREEN);
    over = CreateWindowExA(0, "F95_GREEN", "over", WS_POPUP, 150, 110, 150, 100, 0, 0,
                           GetModuleHandleA(0), 0);
    elsewhere = CreateWindowExA(0, "F95_GREEN", "elsewhere", WS_POPUP | WS_CAPTION, 420, 300, 150,
                                100, 0, 0, GetModuleHandleA(0), 0);
    if (done == 0 || read == 0 || over == 0 || elsewhere == 0) {
        ExitProcess(1);
    }
    ShowWindow(over, SW_SHOWNOACTIVATE);
    UpdateWindow(over);
    pump(0, 300);
    ShowWindow(elsewhere, SW_SHOW);
    pump(0, 300);
    DestroyWindow(elsewhere);
    pump(0, 100);
    SetEvent(done);
    pump(read, WAIT_MS);
    DestroyWindow(over);
    ExitProcess(0);
}

void mainCRTStartup(void)
{
    char command[] = "APP.EXE /child";
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION started;
    void *done;
    void *read;
    void *red;

    if (has_word("/child")) {
        run_child();
    }
    done = CreateEventA(0, 1, 0, DONE_EVENT);
    read = CreateEventA(0, 1, 0, READ_EVENT);
    register_class("F95_RED", RED);
    red = CreateWindowExA(0, "F95_RED", "red", WS_POPUP | WS_CAPTION, 40, 40, 360, 240, 0, 0,
                          GetModuleHandleA(0), 0);
    if (done == 0 || read == 0 || red == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    ShowWindow(red, SW_SHOW);
    UpdateWindow(red);
    pump(0, 200);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    pump(done, WAIT_MS);
    pump(0, 500);
    if (GetForegroundWindow() == red) {
        void *screen = GetDC(0);

        checks |= APP_GUI_RAISE_ACTIVE;
        if (GetPixel(screen, 225, 160) == RED && GetPixel(screen, 160, 200) == RED) {
            checks |= APP_GUI_RAISE_REPAINTED;
        }
        ReleaseDC(0, screen);
    }
    SetEvent(read);
    if (WaitForSingleObject(started.hProcess, WAIT_MS) == 0) {
        checks |= APP_GUI_RAISE_ENDED;
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    DestroyWindow(red);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
