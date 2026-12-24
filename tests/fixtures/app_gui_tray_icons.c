/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Icons a program puts into the taskbar's notification area, beside SHELL.EXE
 * (ADR-675): the requests it refuses, two icons drawn in their places, one
 * given another picture, the points of an icon's place that answer the
 * pointer, an icon that asked for no messages, one whose window is gone,
 * which the pointer drops, and a click, which leaves the active window
 * active. Q95ICON holds the rest. It reports what it found in its exit status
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned long cb;
    unsigned long reserved[16];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

typedef struct
{
    unsigned long cbSize;
    void *hWnd;
    unsigned int uID;
    unsigned int uFlags;
    unsigned int uCallbackMessage;
    void *hIcon;
    char szTip[64];
} NOTIFYICONDATAA;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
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
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                unsigned char cPlanes, unsigned char cBitsPixel,
                                                const unsigned char *lpbANDbits,
                                                const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall Shell_NotifyIconA(unsigned long dwMessage,
                                                      NOTIFYICONDATAA *lpData);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_QUIT 0x0012U
#define WM_MOUSEMOVE 0x0200
#define PM_REMOVE 1U
#define GW_HWNDNEXT 2U
#define GW_CHILD 5U
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define NIM_ADD 0UL
#define NIM_MODIFY 1UL
#define NIM_DELETE 2UL
#define NIF_MESSAGE 1U
#define NIF_ICON 2U
#define NIF_TIP 4U
#define WAIT_OBJECT_0 0UL

#define ICON_MESSAGE 0x0405U
#define NO_ICON ((void *) 0x1234)
#define FOUND_MS 20000UL
#define DRAWN_MS 2000UL
#define TOLD_MS 80UL
#define STEP_MS 20UL

/* The area with no icon, one, two and three (Q95ICON: 575, 557, 540 and 523 to 638). */
#define WIDTH_BARE 63
#define WIDTH_TWO 98
#define WIDTH_THREE 115

/* In the area's window: the first icon's corner, the second's and third's columns. */
#define FIRST 3
#define SECOND 20
#define THIRD 37
#define ICON 16
#define ROW 11

#define FACE 0xC0C0C0UL
#define BLACK 0x000000UL
#define WHITE 0xFFFFFFUL

static void *area;
static void *own_window;
static unsigned int told_id;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == ICON_MESSAGE) {
        if (lparam == WM_MOUSEMOVE) {
            told_id = wparam;
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* What arrives in some milliseconds, handled. */
static void settle(unsigned long milliseconds)
{
    MSG message;

    for (unsigned long waited = 0; waited < milliseconds; waited += STEP_MS) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(STEP_MS);
    }
}

static void *make_window(const char *title, int x)
{
    return CreateWindowExA(0, "TrayUser", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, x, 40, 120, 60,
                           0, 0, GetModuleHandleA(0), 0);
}

/* The bar's notification area, once the bar is shown. */
static void *find_area(void *bar)
{
    char name[32];
    void *child = GetWindow(bar, GW_CHILD);

    while (child != 0 && (GetClassNameA(child, name, sizeof(name)) == 0 ||
                          !app_text_equal(name, "TrayNotifyWnd"))) {
        child = GetWindow(child, GW_HWNDNEXT);
    }

    return child;
}

static int width(void)
{
    RECT place = {0, 0, 0, 0};

    GetWindowRect(area, &place);

    return (int) (place.right - place.left);
}

/* A pixel of the area's window, waited for until it is painted so. */
static int shows(int x, int y, unsigned long color)
{
    RECT place = {0, 0, 0, 0};
    int as_asked = 0;

    GetWindowRect(area, &place);
    for (unsigned long waited = 0; waited < DRAWN_MS && !as_asked; waited += STEP_MS) {
        void *screen = GetDC(0);

        as_asked = GetPixel(screen, (int) place.left + x, (int) place.top + y) == color;
        ReleaseDC(0, screen);
        if (!as_asked) {
            settle(STEP_MS);
        }
    }

    return as_asked;
}

/* A 16x16 square of a colour and nothing round it. */
static int square_at(int x, unsigned long color)
{
    return shows(x, FIRST, color) && shows(x + ICON - 1, FIRST + ICON - 1, color) &&
           shows(x - 1, ROW, FACE) && shows(x + ICON, ROW, FACE) &&
           shows(x + ICON / 2, FIRST - 1, FACE) && shows(x + ICON / 2, FIRST + ICON, FACE);
}

static void point_at(int x, int y)
{
    RECT place = {0, 0, 0, 0};

    GetWindowRect(area, &place);
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                ((unsigned long) (place.left + x) * 65536UL + 639UL) / 640UL,
                ((unsigned long) (place.top + y) * 65536UL + 479UL) / 480UL, 0, 0);
}

/* The icon whose window hears of the pointer at a point of the area's window, 0 for none. */
static unsigned int told_at(int x, int y)
{
    told_id = 0;
    point_at(x, y);
    settle(TOLD_MS);

    return told_id;
}

static int request(unsigned long message, void *window, unsigned int id, unsigned int flags,
                   void *icon, unsigned long size)
{
    NOTIFYICONDATAA data;

    app_fill(&data, 0, sizeof(data));
    data.cbSize = size;
    data.hWnd = window;
    data.uID = id;
    data.uFlags = flags;
    data.uCallbackMessage = ICON_MESSAGE;
    data.hIcon = icon;

    return Shell_NotifyIconA(message, &data);
}

static unsigned long use_area(void *black, void *white)
{
    const unsigned int all = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    const unsigned long size = sizeof(NOTIFYICONDATAA);
    unsigned long checks = 0;
    void *gone;

    if (request(NIM_ADD, own_window, 1, all, black, size - 1) == 0 &&
        request(NIM_ADD, own_window, 1, all, NO_ICON, size) == 0 &&
        request(NIM_MODIFY, own_window, 1, all, black, size) == 0 && width() == WIDTH_BARE) {
        checks |= APP_TRAY_ICONS_REFUSED;
    }

    if (request(NIM_ADD, own_window, 1, all, black, size) == 1 &&
        request(NIM_ADD, own_window, 2, all, white, size) == 1 && width() == WIDTH_TWO &&
        square_at(FIRST, BLACK) && square_at(SECOND, WHITE)) {
        checks |= APP_TRAY_ICONS_DRAWN;
    }

    /* Its picture alone: it is still told of the pointer. A bad picture leaves the one it has. */
    if (request(NIM_MODIFY, own_window, 1, NIF_ICON, white, size) == 1 &&
        square_at(FIRST, WHITE) &&
        request(NIM_MODIFY, own_window, 1, NIF_ICON, NO_ICON, size) == 0 &&
        square_at(FIRST, WHITE) && told_at(ROW, ROW) == 1 && width() == WIDTH_TWO) {
        checks |= APP_TRAY_ICONS_CHANGED;
    }

    /* An icon's place is 17 pixels a side from its corner. */
    if (told_at(ROW, FIRST) == 1 && told_at(ROW, FIRST - 1) == 0 && told_at(ROW, FIRST + 16) == 1 &&
        told_at(ROW, FIRST + 17) == 0 && told_at(FIRST - 1, ROW) == 0 &&
        told_at(SECOND - 1, ROW) == 1 && told_at(SECOND, ROW) == 2) {
        checks |= APP_TRAY_ICONS_PLACES;
    }

    if (request(NIM_ADD, own_window, 3, NIF_ICON, black, size) == 1 && square_at(THIRD, BLACK) &&
        told_at(THIRD + ICON / 2, ROW) == 0 && width() == WIDTH_THREE &&
        request(NIM_DELETE, own_window, 3, 0, 0, size) == 1 && width() == WIDTH_TWO) {
        checks |= APP_TRAY_ICONS_SILENT;
    }

    /* The pointer comes from elsewhere: resting where it is, it would tell nobody. */
    gone = make_window("TRAY GONE", 300);
    if (request(NIM_ADD, gone, 4, all, black, size) == 1 && told_at(ROW, ROW) == 1) {
        int kept;

        DestroyWindow(gone);
        settle(TOLD_MS);
        kept = width() == WIDTH_THREE;
        told_at(THIRD + ICON / 2, ROW);
        if (kept && width() == WIDTH_TWO && told_at(ROW, ROW) == 1 &&
            told_at(SECOND + ICON / 2, ROW) == 2) {
            checks |= APP_TRAY_ICONS_GONE;
        }
    }

    SetForegroundWindow(own_window);
    settle(TOLD_MS);
    if (told_at(ROW, ROW) == 1) {
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        settle(TOLD_MS);
        if (GetForegroundWindow() == own_window) {
            checks |= APP_TRAY_ICONS_INACTIVE;
        }
    }

    request(NIM_DELETE, own_window, 1, 0, 0, size);
    request(NIM_DELETE, own_window, 2, 0, 0, size);
    if (width() != WIDTH_BARE) {
        checks = 0;
    }

    return checks;
}

void mainCRTStartup(void)
{
    static STARTUPINFOA startup;
    static char command[] = "SHELL.EXE";
    static unsigned char nothing[ICON * ICON / 8];
    static unsigned char everything[ICON * ICON / 8];
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "TrayUser"};
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;
    void *bar = 0;
    void *black;
    void *white;

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);
    app_fill(everything, 0xFF, sizeof(everything));
    black = CreateIcon(class_info.hInstance, ICON, ICON, 1, 1, nothing, nothing);
    white = CreateIcon(class_info.hInstance, ICON, ICON, 1, 1, nothing, everything);
    own_window = make_window("TRAY USER", 40);

    startup.cb = sizeof(startup);
    if (CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        for (unsigned long waited = 0; waited < FOUND_MS && area == 0; waited += STEP_MS) {
            settle(STEP_MS);
            bar = FindWindowA("Shell_TrayWnd", 0);
            if (bar != 0 && IsWindowVisible(bar)) {
                area = find_area(bar);
            }
        }
        if (area != 0) {
            checks = use_area(black, white);
        }
        PostMessageA(bar, WM_QUIT, 0, 0);
        if (WaitForSingleObject(shell.hProcess, FOUND_MS) != WAIT_OBJECT_0) {
            checks = 0;
        }
        CloseHandle(shell.hThread);
        CloseHandle(shell.hProcess);
    }
    DestroyWindow(own_window);
    DestroyIcon(white);
    DestroyIcon(black);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
