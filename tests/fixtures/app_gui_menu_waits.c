/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What goes on in a program while one of its menus is open and waits, each
 * step taken from inside WM_ENTERIDLE: a message it posts is dispatched, and
 * the owner told again after it that the menu is idle (Q41MDIB, remax). A
 * thread clicks the desktop if a menu stays open for two seconds, so that a
 * step that never comes ends the program with its check failed. It reports
 * what it found in its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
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
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);

#define WM_COMMAND 0x0111U
#define WM_SYSCOMMAND 0x0112U
#define WM_ENTERIDLE 0x0121U
#define WM_ASKED 0x0401U
#define SC_KEYMENU 0xF100U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define PM_REMOVE 0x0001U
#define MF_STRING 0x0000U
#define MF_POPUP 0x0010U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL

/* How long a menu may stay open before the watcher closes it, and how often it looks. */
#define STUCK_LOOKS 40
#define LOOK_MS 50UL

/* What the program does the next times it is told that its menu is idle. */
typedef enum
{
    StepNone,
    StepPost,
    StepPosted,
    StepLeave
} step_t;

static void *window_m;
static volatile step_t step;
static volatile int menu_open;
static volatile int stuck;
static volatile int done;
static int posted_inside;
static int commands;

static void escape(void)
{
    int times;

    /* The first closes the popup, the second leaves the bar. */
    for (times = 0; times < 2; times++) {
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
    }
}

static void click_at(unsigned long x, unsigned long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                (x * 65536UL + SCREEN_WIDTH - 1) / SCREEN_WIDTH,
                (y * 65536UL + SCREEN_HEIGHT - 1) / SCREEN_HEIGHT, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void take_step(void)
{
    step_t now = step;

    step = StepLeave;
    switch (now) {
    case StepPost:
        step = StepPosted;
        PostMessageA(window_m, WM_ASKED, 0, 0);
        break;
    case StepPosted:
        posted_inside *= 2;
        escape();
        break;
    case StepNone:
    case StepLeave:
        step = StepNone;
        break;
    }
}

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE) {
        take_step();
        return 0;
    }
    if (message == WM_ASKED) {
        posted_inside = menu_open;
        return 0;
    }
    if (message == WM_COMMAND) {
        commands++;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static unsigned long __stdcall watch(void *unused)
{
    int looks = 0;

    (void) unused;
    while (!done) {
        Sleep(LOOK_MS);
        looks = menu_open ? looks + 1 : 0;
        if (looks == STUCK_LOOKS) {
            stuck++;
            looks = 0;
            click_at(5, 470);
        }
    }

    return 0;
}

/* The File menu opened by its letter, @p first the first thing done in it; whether it ended itself. */
static int by_keys(step_t first)
{
    int before = stuck;

    step = first;
    menu_open = 1;
    SendMessageA(window_m, WM_SYSCOMMAND, SC_KEYMENU, 'f');
    menu_open = 0;
    pump();

    return stuck == before && commands == 0;
}

static unsigned long check_steps(void)
{
    unsigned long checks = 0;

    if (by_keys(StepPost) && posted_inside == 2) {
        checks |= APP_GUI_MENU_WAITS_POSTED;
    }

    return checks;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    unsigned long id;
    void *bar = CreateMenu();
    void *file = CreatePopupMenu();
    void *watcher;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) m_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_MENU_WAITS";
    RegisterClassA(&window_class);

    AppendMenuA(file, MF_STRING, 101, "&Open");
    AppendMenuA(file, MF_STRING, 102, "&Close");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file, "&File");
    window_m = CreateWindowExA(0, "F95_MENU_WAITS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               bar, GetModuleHandleA(0), 0);
    ShowWindow(window_m, SW_SHOW);
    pump();

    watcher = CreateThread(0, 0, (void *) watch, 0, 0, &id);
    if (window_m != 0 && watcher != 0) {
        checks |= check_steps();
    }
    done = 1;
    WaitForSingleObject(watcher, 5000);
    CloseHandle(watcher);
    DestroyWindow(window_m);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
