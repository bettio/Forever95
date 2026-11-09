/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The foreign window program, in two parts. Started with "owner", it shows a
 * window titled FOREIGN OWNER and keeps what it hears until it is closed:
 * whether it was activated again after losing the foreground, given the
 * focus again while the mover's window was there, and moved. Started with
 * "mover" (and "front", to bring it forward before moving it, or "stay",
 * to size it as well, leave it behind and wait), it shows a window of its
 * own, finds the owner's by its title, moves it and brings it to the
 * front, as Q57CON does to its console's window, and reads back where it
 * went and which window is in front. Each reports in its exit status
 * (ADR-029).
 */

#include "app_checks.h"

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);

#define WM_DESTROY 0x0002U
#define WM_MOVE 0x0003U
#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WA_INACTIVE 0U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U

#define OWNER_TITLE "FOREIGN OWNER"
#define MOVER_TITLE "MOVER"
#define MOVED_X 40
#define MOVED_Y 40
#define OWNER_WIDTH 200
#define OWNER_HEIGHT 120
/* What "stay" makes of it as well: a size of its own. */
#define SIZED_WIDTH 240
#define SIZED_HEIGHT 150

static int lost_foreground;
static int activated_again;
static int focused_again;
static int moved;

static long __stdcall owner_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                      long lParam)
{
    switch (message) {
        /*
         * Only while the mover's window is there: once it goes, the owner is
         * activated again whatever the mover did.
         */
        case WM_ACTIVATE:
            if ((wParam & 0xFFFFU) == WA_INACTIVE) {
                lost_foreground = 1;
            } else if (lost_foreground && FindWindowA(0, MOVER_TITLE) != 0) {
                activated_again = 1;
            }
            break;
        case WM_SETFOCUS:
            focused_again = focused_again || (lost_foreground && FindWindowA(0, MOVER_TITLE) != 0);
            break;
        case WM_MOVE:
            /* The client's corner, on the screen, once the window went to (40, 40). */
            moved = moved || ((short) (lParam & 0xFFFF) > MOVED_X &&
                              (short) (lParam & 0xFFFF) < MOVED_X + 10 &&
                              (short) ((unsigned long) lParam >> 16) > MOVED_Y &&
                              (short) ((unsigned long) lParam >> 16) < MOVED_Y + 30);
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static long __stdcall mover_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                      long lParam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void *show(const char *class_name, const char *title, int x, int y, int width, int height)
{
    WNDCLASSA window_class;
    void *instance = GetModuleHandleA(0);
    void *hwnd;

    window_class.style = 0;
    window_class.lpfnWndProc =
        class_name[0] == 'O' ? (void *) owner_procedure : (void *) mover_procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = class_name;
    if (RegisterClassA(&window_class) == 0) {
        return 0;
    }
    hwnd = CreateWindowExA(0, class_name, title, WS_OVERLAPPEDWINDOW, x, y, width, height, 0, 0,
                           instance, 0);
    if (hwnd != 0) {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    }

    return hwnd;
}

static void owner(void)
{
    unsigned long checks = 0;
    MSG message;

    if (show("OwnerClass", OWNER_TITLE, 200, 150, OWNER_WIDTH, OWNER_HEIGHT) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    while (GetMessageA(&message, 0, 0, 0)) {
        DispatchMessageA(&message);
    }
    if (activated_again) {
        checks |= APP_FOREIGN_OWNER_ACTIVATED;
    }
    if (focused_again) {
        checks |= APP_FOREIGN_OWNER_FOCUSED;
    }
    if (moved) {
        checks |= APP_FOREIGN_OWNER_MOVED;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static int has_word(const char *word);

static void mover(void)
{
    int front_first = has_word("front");
    int stay = has_word("stay");
    unsigned long checks = 0;
    unsigned long pid = 0;
    RECT rect = {0, 0, 0, 0};
    void *own = show("MoverClass", MOVER_TITLE, 300, 250, 160, 100);
    void *target = FindWindowA(0, OWNER_TITLE);

    if (own != 0 && target != 0 && GetWindowThreadProcessId(target, &pid) != 0 &&
        pid != GetCurrentProcessId() && GetForegroundWindow() == own) {
        checks |= APP_FOREIGN_MOVER_FOUND;
    }
    /*
     * Started with "front" as well, it brings the owner forward before it
     * moves it, so that only the move itself can leave the frame owed.
     */
    if (front_first && target != 0 && SetForegroundWindow(target) &&
        GetForegroundWindow() == target) {
        checks |= APP_FOREIGN_MOVER_FOREGROUND;
    }
    if (stay && target != 0 &&
        SetWindowPos(target, 0, MOVED_X, MOVED_Y, SIZED_WIDTH, SIZED_HEIGHT, SWP_NOZORDER) &&
        GetWindowRect(target, &rect) && rect.left == MOVED_X && rect.top == MOVED_Y &&
        rect.right == MOVED_X + SIZED_WIDTH && rect.bottom == MOVED_Y + SIZED_HEIGHT) {
        checks |= APP_FOREIGN_MOVER_PLACED;
    } else if (!stay && target != 0 &&
               SetWindowPos(target, 0, MOVED_X, MOVED_Y, 0, 0, SWP_NOZORDER | SWP_NOSIZE) &&
               GetWindowRect(target, &rect) && rect.left == MOVED_X && rect.top == MOVED_Y &&
               rect.right == MOVED_X + OWNER_WIDTH && rect.bottom == MOVED_Y + OWNER_HEIGHT) {
        checks |= APP_FOREIGN_MOVER_PLACED;
    }
    /*
     * Started with "stay", it moves and sizes the owner, leaves it behind its
     * own window, and waits until it is closed.
     */
    if (stay) {
        MSG message;

        while (GetMessageA(&message, 0, 0, 0)) {
            DispatchMessageA(&message);
        }
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (!front_first && target != 0 && SetForegroundWindow(target) &&
        GetForegroundWindow() == target) {
        checks |= APP_FOREIGN_MOVER_FOREGROUND;
    }
    /* The owner hears of it while this window is still there. */
    Sleep(100);
    if (own != 0) {
        DestroyWindow(own);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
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

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    if (has_word("owner")) {
        owner();
    }
    mover();
}
