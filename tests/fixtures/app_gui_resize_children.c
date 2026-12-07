/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window that does not clip its children, of a class drawn whole when its
 * size changes, erases over its children when it is sized with its corner
 * kept. A child its WM_SIZE leaves in place shows again after, whoever sizes
 * the window: its own thread, and another thread, as SHOTS sizes Paint's
 * frame from its own process and Paint's tool box must show again. It
 * reports what it found in its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);

#define CS_VREDRAW 0x0001UL
#define CS_HREDRAW 0x0002UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define PM_REMOVE 0x0001U
#define RED 0x000000FFUL
#define GREEN 0x0000FF00UL
/* How many times the child is read, 10 ms apart, before giving up: 2 s. */
#define LOOKS 200

static void *frame;
static long child_x;
static long child_y;
static volatile int sized;

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* Whether the child shows on the screen, once the frame was sized, within two seconds. */
static int child_shows(void)
{
    for (int look = 0; look < LOOKS; look++) {
        void *screen;
        unsigned long pixel;

        pump();
        screen = GetDC(0);
        pixel = GetPixel(screen, (int) child_x, (int) child_y);
        ReleaseDC(0, screen);
        if (sized && pixel == GREEN) {
            return 1;
        }
        Sleep(10);
    }

    return 0;
}

static unsigned long __stdcall sizer(void *unused)
{
    (void) unused;
    SetWindowPos(frame, 0, 0, 0, 380, 280, SWP_NOMOVE | SWP_NOZORDER);
    sized = 1;

    return 0;
}

static void register_class(const char *name, unsigned long style, unsigned long colour)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.style = style;
    window_class.lpfnWndProc = (void *) DefWindowProcA;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(colour);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long id;
    void *child;
    void *thread;
    RECT place;

    register_class("F95_SIZED", CS_HREDRAW | CS_VREDRAW, RED);
    register_class("F95_KEPT", 0, GREEN);
    frame = CreateWindowExA(0, "F95_SIZED", "sized", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100,
                            300, 200, 0, 0, GetModuleHandleA(0), 0);
    child = CreateWindowExA(0, "F95_KEPT", "", WS_CHILD | WS_VISIBLE, 10, 10, 40, 40, frame, 0,
                            GetModuleHandleA(0), 0);
    if (frame == 0 || child == 0 || !GetWindowRect(child, &place)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    child_x = (place.left + place.right) / 2;
    child_y = (place.top + place.bottom) / 2;
    sized = 1;
    if (!child_shows()) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /* Sized by its own thread. */
    sized = 0;
    SetWindowPos(frame, 0, 0, 0, 340, 240, SWP_NOMOVE | SWP_NOZORDER);
    sized = 1;
    if (child_shows()) {
        checks |= APP_GUI_RESIZE_CHILDREN_OWN;
    }

    /* Sized by another thread, as another process sizes it. */
    sized = 0;
    thread = CreateThread(0, 0, sizer, 0, 0, &id);
    if (thread != 0) {
        if (child_shows()) {
            checks |= APP_GUI_RESIZE_CHILDREN_OTHER;
        }
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }

    DestroyWindow(frame);
    pump();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
