/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window told that it is active, whose thread answers late: before
 * DefWindowProcA gives it the focus, another thread's window has taken the
 * foreground, and with it the keyboard, which stays there. The same for a
 * dialog, which gives the focus back to the control that had it. Events hold
 * each window inside its WM_ACTIVATE until the other one is in front, so the
 * order is always this. Activated again, the window has the focus as any
 * other. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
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
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                const void *lpTemplate,
                                                                void *hWndParent,
                                                                void *lpDialogFunc,
                                                                long dwInitParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define WM_ACTIVATE 0x0006U
#define WM_INITDIALOG 0x0110U
#define ID_FIRST 101
#define ID_SECOND 102
#define WAIT_MS 20000UL

/* A popup with a caption, not WS_VISIBLE, holding two edits. Every item starts on a DWORD. */
/* clang-format off: one line for the header, one for each item. */
__attribute__((aligned(4))) static const unsigned short layout[] = {
    0x0080, 0x80C0, 0x0000, 0x0000, 2, 10, 90, 120, 60, 0, 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 5, 60, 12, ID_FIRST, 0xFFFF, 0x0081, 0, 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 25, 60, 12, ID_SECOND, 0xFFFF, 0x0081, 0, 0, 0,
};
/* clang-format on */

/* The window is told; the other is in front; the window has answered; the other has looked. */
static void *told;
static void *taken;
static void *answered;
static void *looked;
static volatile int held;

static void *front;
static volatile unsigned long checks;

/* Inside a WM_ACTIVATE: the other thread's window takes the foreground before it is answered. */
static void answer_late(unsigned int message, unsigned int wparam)
{
    if (message == WM_ACTIVATE && (wparam & 0xFFFFU) != 0 && held) {
        held = 0;
        SetEvent(told);
        WaitForSingleObject(taken, WAIT_MS);
    }
}

static long __stdcall late_procedure(void *window, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    answer_late(message, wparam);

    return DefWindowProcA(window, message, wparam, lparam);
}

static int __stdcall late_dialog(void *box, unsigned int message, unsigned int wparam, long lparam)
{
    (void) box;
    (void) lparam;
    answer_late(message, wparam);

    return message == WM_INITDIALOG;
}

static void *make_window(const char *title, int x)
{
    return CreateWindowExA(0, "F95_LATE", title, WS_OVERLAPPEDWINDOW, x, 20, 200, 120, 0, 0,
                           GetModuleHandleA(0), 0);
}

/* The other window comes to the front when the late one is told, and is asked for the focus once
 * that one has answered. */
static void come_first(unsigned long check)
{
    if (WaitForSingleObject(told, WAIT_MS) != 0) {
        return;
    }
    ShowWindow(front, SW_SHOW);
    SetForegroundWindow(front);

    int first = GetForegroundWindow() == front && GetFocus() == front;

    SetEvent(taken);
    WaitForSingleObject(answered, WAIT_MS);
    if (first && GetForegroundWindow() == front && GetFocus() == front) {
        checks |= check;
    }
    SetEvent(looked);
}

static unsigned long __stdcall other_thread(void *unused)
{
    (void) unused;
    front = make_window("Front", 240);
    come_first(APP_GUI_LATE_FOCUS_WINDOW);
    come_first(APP_GUI_LATE_FOCUS_DIALOG);
    DestroyWindow(front);

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, late_procedure, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_LATE"};
    void *window;
    void *box;
    void *other;

    told = CreateEventA(0, 0, 0, 0);
    taken = CreateEventA(0, 0, 0, 0);
    answered = CreateEventA(0, 0, 0, 0);
    looked = CreateEventA(0, 0, 0, 0);
    (void) RegisterClassA(&kind);
    window = make_window("Late", 20);
    box = CreateDialogIndirectParamA(GetModuleHandleA(0), layout, 0, (void *) late_dialog, 0);
    other = CreateThread(0, 0, (void *) other_thread, 0, 0, 0);
    if (window == 0 || box == 0 || other == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    held = 1;
    ShowWindow(window, SW_SHOW);
    SetEvent(answered);
    WaitForSingleObject(looked, WAIT_MS);

    SetForegroundWindow(window);
    if (GetFocus() == window) {
        checks |= APP_GUI_LATE_FOCUS_AGAIN;
    }

    /* The dialog goes to the back with its second edit focused, which it is to have again. */
    ShowWindow(box, SW_SHOW);
    SetForegroundWindow(box);
    SetFocus(GetDlgItem(box, ID_SECOND));
    SetForegroundWindow(window);
    held = 1;
    SetForegroundWindow(box);
    SetEvent(answered);
    WaitForSingleObject(looked, WAIT_MS);
    SetForegroundWindow(window);
    SetForegroundWindow(box);
    if (GetFocus() == GetDlgItem(box, ID_SECOND)) {
        checks |= APP_GUI_LATE_FOCUS_CONTROL;
    }

    WaitForSingleObject(other, WAIT_MS);
    CloseHandle(other);
    DestroyWindow(box);
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
