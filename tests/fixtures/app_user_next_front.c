/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Which window comes to the front when the front one goes: the one that was
 * active before it, and where that has gone too, as a dialog does, the topmost
 * that can, whether it is the same program's or another's and whichever was
 * used last; but none that is disabled, by its own program or by another. The
 * program starts itself with "/other" for the other program's two windows. Each
 * line says what is looked at, and 1 where it is so, and Windows 95 says the
 * same.
 */

#include "app_support.h"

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
    unsigned long cb;
    void *words[8];
    unsigned long numbers[5];
    void *more[4];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);

#define WM_ENOUGH 0x0500U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define PM_REMOVE 1U
#define HWND_BOTTOM ((void *) 1)
/* SWP_NOSIZE, SWP_NOMOVE and SWP_NOACTIVATE. */
#define ONLY_LOWERED 0x0013U
#define SW_HIDE 0
#define PATIENCE 5000UL
#define TURNS 8

static void *ours;
static void *others[2];

static void say(const char *what, int so)
{
    static const char end[2][4] = {" 0\r\n", " 1\r\n"};
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), what, app_strlen(what), &written, 0);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), end[so != 0], sizeof(end[0]), &written, 0);
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENOUGH) {
        ExitProcess(0);
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *make(const char *title, int at)
{
    return CreateWindowExA(0, "NextFront", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20 + 40 * at,
                           20 + 40 * at, 200, 120, 0, 0, GetModuleHandleA(0), 0);
}

/* Both programs have their turns, for one hears of the other's window only then. */
static void take_turns(void)
{
    MSG message;
    int turn;

    for (turn = 0; turn < TURNS; turn++) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
}

static void bring_up(void *hwnd)
{
    unsigned long begun = GetTickCount();

    SetForegroundWindow(hwnd);
    do {
        take_turns();
    } while (GetForegroundWindow() != hwnd && GetTickCount() - begun < PATIENCE);
}

/* A window in front of all, and one before it that has gone again. */
static void *front_after_one_gone(void)
{
    void *front = make("front", 4);
    void *gone;

    bring_up(front);
    gone = make("gone", 5);
    bring_up(gone);
    DestroyWindow(gone);
    take_turns();

    return GetForegroundWindow() == front ? front : 0;
}

static int in_front(void *hwnd)
{
    take_turns();

    return GetForegroundWindow() == hwnd;
}

static void the_one_before(void)
{
    void *front;

    bring_up(others[1]);
    bring_up(ours);
    bring_up(others[0]);
    front = make("front", 4);
    bring_up(front);
    SetWindowPos(others[0], HWND_BOTTOM, 0, 0, 0, 0, ONLY_LOWERED);
    take_turns();
    DestroyWindow(front);
    say("the one before it, though it is the lowest", in_front(others[0]));
}

static void the_topmost(void)
{
    void *front;

    bring_up(ours);
    bring_up(others[1]);
    bring_up(others[0]);
    front = front_after_one_gone();
    DestroyWindow(front);
    say("that one gone, another program's, being topmost", front != 0 && in_front(others[0]));

    bring_up(others[1]);
    bring_up(others[0]);
    bring_up(ours);
    front = front_after_one_gone();
    SetWindowPos(ours, HWND_BOTTOM, 0, 0, 0, 0, ONLY_LOWERED);
    take_turns();
    DestroyWindow(front);
    say("not its own that was used last and is the lowest", front != 0 && in_front(others[0]));

    bring_up(others[1]);
    bring_up(others[0]);
    bring_up(ours);
    front = front_after_one_gone();
    DestroyWindow(front);
    say("its own where that is topmost", front != 0 && in_front(ours));

    bring_up(ours);
    bring_up(others[1]);
    bring_up(others[0]);
    front = front_after_one_gone();
    ShowWindow(front, SW_HIDE);
    say("the same for a front window that hides", front != 0 && in_front(others[0]));
    DestroyWindow(front);
}

/* EnableWindow is for any program's windows, and one that is disabled is passed over. */
static void a_disabled_one(void)
{
    void *front;
    int answers;

    bring_up(ours);
    bring_up(others[1]);
    bring_up(others[0]);
    front = front_after_one_gone();
    answers = EnableWindow(others[0], 0) == 0 && !IsWindowEnabled(others[0]);
    DestroyWindow(front);
    say("another program's topmost, disabled from here, is passed over",
        front != 0 && answers && in_front(others[1]));
    answers = EnableWindow(others[0], 1) != 0 && IsWindowEnabled(others[0]);
    say("and enabled again", answers);
}

static void other_program(void)
{
    MSG message;

    (void) make("second", 1);
    (void) make("first", 2);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}

static void *start_other(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[80];
    unsigned long length = GetModuleFileNameA(0, command, sizeof(command) - 8);
    unsigned long begun = GetTickCount();
    int index;

    for (index = 0; index < 8; index++) {
        command[length + (unsigned long) index] = " /other"[index];
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        return 0;
    }
    CloseHandle(started.hThread);
    while ((others[0] == 0 || others[1] == 0) && GetTickCount() - begun < PATIENCE) {
        take_turns();
        others[0] = FindWindowA("NextFront", "first");
        others[1] = FindWindowA("NextFront", "second");
    }

    return started.hProcess;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);
    void *other;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "NextFront";
    (void) RegisterClassA(&wc);
    if (length > 6 && app_text_equal(line + length - 6, "/other")) {
        other_program();
    }
    ours = make("ours", 3);
    other = start_other();
    say("another program's windows", others[0] != 0 && others[1] != 0);
    the_one_before();
    the_topmost();
    a_disabled_one();
    PostMessageA(others[0], WM_ENOUGH, 0, 0);
    WaitForSingleObject(other, PATIENCE);
    CloseHandle(other);
    ExitProcess(0);
}
