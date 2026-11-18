/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's TASKMAN.EXE, started beside three windows of this program's:
 * one with an icon set by WM_SETICON, one with only its class's, one that
 * answers WM_QUERYDRAGICON. TASKMAN lists them, asks each its icon from its
 * own thread, and acts on them from its menus, which this program chooses by
 * posting their commands: Cascade, Minimize, Switch To, Run Application and
 * Shutdown Windows (each box cancelled), and at its end it keeps its
 * settings in the registry. It reports what it found in its exit status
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
} MSG;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *hKey, const char *lpSubKey,
                                                void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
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
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall InSendMessage(void);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);

#define WM_COMMAND 0x0111U
#define WM_CLOSE 0x0010U
#define WM_SETICON 0x0080U
#define WM_GETICON 0x007FU
#define WM_QUERYDRAGICON 0x0037U
#define LB_SETSEL 0x0185U
#define LB_SETCARETINDEX 0x019EU
#define LB_GETCOUNT 0x018BU
#define PM_REMOVE 0x0001U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define ICON_BIG 1U
#define IDCANCEL 2
#define SW_SHOWNORMAL 1U
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define IDI_APPLICATION ((const char *) 32512)
#define WAIT_MS 10000UL
#define SETTLE_MS 600UL

/* TASKMAN's own: its class, its list box, and its menus' commands. */
#define TASKMAN_CLASS "MSTaskSwWClass"
#define TASKMAN_LIST 201
#define ID_RUN 404
#define ID_SHUTDOWN 403
#define ID_SWITCH_TO 424
#define ID_CASCADE 408
#define ID_MINIMIZE 412

#define TASKS 3

static void *tasks[TASKS];
static int asked_icon[TASKS];
static void *taskman;

static int index_of(void *hwnd)
{
    int index;

    for (index = 0; index < TASKS; index++) {
        if (tasks[index] == hwnd) {
            return index;
        }
    }
    return -1;
}

/* TASKMAN asks each window its icon from its own thread, with a send. */
static long __stdcall task_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                long lparam)
{
    int index = index_of(hwnd);

    if ((message == WM_GETICON || message == WM_QUERYDRAGICON) && index >= 0 && InSendMessage()) {
        asked_icon[index] = 1;
    }
    if (message == WM_QUERYDRAGICON && index == 2) {
        return (long) LoadIconA(0, IDI_APPLICATION);
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Messages answered and sends taken, until @p done says so or the time is up. */
static int pump_until(int (*done)(void), unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (done != 0 && done()) {
            return 1;
        }
        if (GetTickCount() - start >= ms) {
            return done == 0;
        }
        Sleep(20);
    }
}

static int taskman_up(void)
{
    taskman = FindWindowA(TASKMAN_CLASS, 0);
    return taskman != 0;
}

static int taskman_gone(void)
{
    return !IsWindow(taskman);
}

static int all_asked(void)
{
    return asked_icon[0] && asked_icon[1] && asked_icon[2];
}

static int iconic_count(void)
{
    int count = 0;
    int index;

    for (index = 0; index < TASKS; index++) {
        count += IsIconic(tasks[index]) ? 1 : 0;
    }
    return count;
}

static int all_iconic(void)
{
    return iconic_count() == TASKS;
}

static int one_restored(void)
{
    return iconic_count() == TASKS - 1;
}

static void *box_named(const char *title)
{
    return FindWindowA("#32770", title);
}

static int run_box_up(void)
{
    return box_named("Run Application") != 0;
}

static int run_box_gone(void)
{
    return box_named("Run Application") == 0;
}

static int exit_box_up(void)
{
    return box_named("Shut Down") != 0 && FindWindowA("FakeDesktopWClass", 0) != 0;
}

static int exit_box_gone(void)
{
    return box_named("Shut Down") == 0 && FindWindowA("FakeDesktopWClass", 0) == 0;
}

/* One of TASKMAN's commands on every task listed, or on the first alone. */
static void command(unsigned int id, int every)
{
    void *list = GetDlgItem(taskman, TASKMAN_LIST);

    SendMessageA(list, LB_SETSEL, 0, -1);
    if (every) {
        SendMessageA(list, LB_SETSEL, 1, -1);
    } else {
        SendMessageA(list, LB_SETSEL, 1, 0);
        SendMessageA(list, LB_SETCARETINDEX, 0, 0);
    }
    PostMessageA(taskman, WM_COMMAND, id, 0);
}

/* The windows each 22 pixels down and right of the one before, the same size (80:186). */
static int cascaded(void)
{
    RECT rects[TASKS];
    int index;
    int other;

    for (index = 0; index < TASKS; index++) {
        GetWindowRect(tasks[index], &rects[index]);
    }
    for (index = 0; index < TASKS; index++) {
        for (other = 0; other < TASKS; other++) {
            long dx = rects[other].left - rects[index].left;
            long dy = rects[other].top - rects[index].top;

            if (dx != dy || dx % 22 != 0 ||
                rects[other].right - rects[other].left != rects[index].right - rects[index].left ||
                rects[other].bottom - rects[other].top != rects[index].bottom - rects[index].top) {
                return 0;
            }
        }
    }
    return rects[0].left != rects[1].left && rects[1].left != rects[2].left &&
           rects[0].left != rects[2].left;
}

static int kept(void)
{
    void *key = 0;
    unsigned char data[64];
    unsigned long size = sizeof(data);
    long found;

    if (RegOpenKeyA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Taskman",
                    &key) != 0) {
        return 0;
    }
    found = RegQueryValueExA(key, "WP", 0, 0, data, &size);
    RegCloseKey(key);
    return found == 0 && size == 44;
}

void mainCRTStartup(void)
{
    static const char *const titles[TASKS] = {"Alpha", "Beta", "Gamma"};
    unsigned long checks = 0;
    WNDCLASSA window_class;
    int index;

    window_class.style = 0;
    window_class.lpfnWndProc = task_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = LoadIconA(0, IDI_APPLICATION);
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_TASK";
    RegisterClassA(&window_class);
    for (index = 0; index < TASKS; index++) {
        tasks[index] = CreateWindowExA(0, "F95_TASK", titles[index],
                                       WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60 + 70 * index,
                                       40 + 50 * index, 240, 160, 0, 0, GetModuleHandleA(0), 0);
    }
    SendMessageA(tasks[0], WM_SETICON, ICON_BIG, (long) LoadIconA(0, IDI_APPLICATION));

    if (WinExec("TASKMAN.EXE", SW_SHOWNORMAL) > 31 && pump_until(taskman_up, WAIT_MS)) {
        checks |= APP_TASKMAN_STARTED;
    }
    if (taskman != 0 && pump_until(all_asked, WAIT_MS) &&
        SendMessageA(GetDlgItem(taskman, TASKMAN_LIST), LB_GETCOUNT, 0, 0) >= TASKS) {
        checks |= APP_TASKMAN_LISTED;
    }

    if (taskman != 0) {
        command(ID_CASCADE, 1);
        pump_until(0, SETTLE_MS);
        if (cascaded()) {
            checks |= APP_TASKMAN_CASCADED;
        }
        command(ID_MINIMIZE, 1);
        if (pump_until(all_iconic, WAIT_MS)) {
            checks |= APP_TASKMAN_MINIMIZED;
        }
        command(ID_SWITCH_TO, 0);
        if (pump_until(one_restored, WAIT_MS)) {
            checks |= APP_TASKMAN_SWITCHED;
        }

        PostMessageA(taskman, WM_COMMAND, ID_RUN, 0);
        if (pump_until(run_box_up, WAIT_MS)) {
            PostMessageA(box_named("Run Application"), WM_COMMAND, IDCANCEL, 0);
            if (pump_until(run_box_gone, WAIT_MS)) {
                PostMessageA(taskman, WM_COMMAND, ID_SHUTDOWN, 0);
                if (pump_until(exit_box_up, WAIT_MS)) {
                    PostMessageA(box_named("Shut Down"), WM_COMMAND, IDCANCEL, 0);
                    if (pump_until(exit_box_gone, WAIT_MS)) {
                        checks |= APP_TASKMAN_BOXES;
                    }
                }
            }
        }

        PostMessageA(taskman, WM_CLOSE, 0, 0);
        if (pump_until(taskman_gone, WAIT_MS) && kept()) {
            checks |= APP_TASKMAN_KEPT;
        }
        /* TASKMAN's process ends just after its window. */
        pump_until(0, SETTLE_MS);
    }

    for (index = 0; index < TASKS; index++) {
        DestroyWindow(tasks[index]);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
