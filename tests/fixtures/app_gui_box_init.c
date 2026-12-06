/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A message box is a dialog told WM_INITDIALOG: a WH_CBT hook subclasses the
 * box as it is made, as MFC's does, and the box's WM_INITDIALOG finds it still
 * hidden and its owner already disabled, so that the hook's procedure may
 * centre it over its owner, as MFC does Paint's and WordPad's boxes (run 12's
 * SHOTSPA PA10, SHOTSWP WP09). A timer closes the box once it shows, where the
 * procedure put it. It reports through its exit status (ADR-029).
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

typedef long(__stdcall *WNDPROC)(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam);

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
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
__declspec(dllimport) long __stdcall CallWindowProcA(WNDPROC lpPrevWndFunc, void *hWnd,
                                                    unsigned int Msg, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hmod,
                                                       unsigned long dwThreadId);
__declspec(dllimport) long __stdcall CallNextHookEx(void *hhk, int nCode, unsigned int wParam,
                                                   long lParam);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                     unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WH_CBT 5
#define HCBT_CREATEWND 3
#define GWL_WNDPROC (-4)
#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define WM_TIMER 0x0113U
#define IDOK 1
#define MB_OK 0U
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define BOX_TIMER 1U

static unsigned long checks;
static void *owner;
static void *hook;
static void *box;
static WNDPROC box_old;
static int told;
static int hidden_then;
static int disabled_then;
static RECT centred;
static RECT shown;

static long __stdcall box_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    if (message == WM_INITDIALOG) {
        RECT frame;
        RECT around;

        told++;
        hidden_then = !IsWindowVisible(hwnd);
        disabled_then = !IsWindowEnabled(owner);
        GetWindowRect(hwnd, &frame);
        GetWindowRect(owner, &around);
        centred.left = around.left + ((around.right - around.left) - (frame.right - frame.left)) / 2;
        centred.top = around.top + ((around.bottom - around.top) - (frame.bottom - frame.top)) / 2;
        SetWindowPos(hwnd, 0, centred.left, centred.top, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    return CallWindowProcA(box_old, hwnd, message, wparam, lparam);
}

static int dialog(void *hwnd)
{
    static const char expected[] = "#32770";
    char name[16];
    int at = 0;

    if (GetClassNameA(hwnd, name, sizeof(name)) == 0) {
        return 0;
    }
    while (expected[at] != 0 && name[at] == expected[at]) {
        at++;
    }

    return expected[at] == 0 && name[at] == 0;
}

static long __stdcall cbt(int code, unsigned int wparam, long lparam)
{
    if (code == HCBT_CREATEWND && box == 0 && dialog((void *) wparam)) {
        box = (void *) wparam;
        box_old = (WNDPROC) SetWindowLongA(box, GWL_WNDPROC, (long) box_procedure);
    }

    return CallNextHookEx(hook, code, wparam, lparam);
}

static long __stdcall owner_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_TIMER && wparam == BOX_TIMER) {
        KillTimer(hwnd, BOX_TIMER);
        if (box != 0) {
            GetWindowRect(box, &shown);
            PostMessageA(box, WM_COMMAND, IDOK, 0);
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, (void *) owner_procedure, 0, 0, 0, 0, 0, 0, 0, "Owner"};
    int answer;

    kind.hInstance = GetModuleHandleA(0);
    RegisterClassA(&kind);
    owner = CreateWindowExA(0, "Owner", "Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 560,
                            410, 0, 0, kind.hInstance, 0);
    hook = SetWindowsHookExA(WH_CBT, (void *) cbt, 0, GetCurrentThreadId());
    if (owner == 0 || hook == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    SetTimer(owner, BOX_TIMER, 300, 0);
    answer = MessageBoxA(owner, "Told", "Box", MB_OK);
    UnhookWindowsHookEx(hook);
    if (told == 1 && hidden_then) {
        checks |= APP_GUI_BOX_INIT_TOLD;
    }
    if (told == 1 && disabled_then) {
        checks |= APP_GUI_BOX_INIT_OWNER;
    }
    if (told == 1 && shown.left == centred.left && shown.top == centred.top) {
        checks |= APP_GUI_BOX_INIT_CENTRED;
    }
    if (answer == IDOK) {
        checks |= APP_GUI_BOX_INIT_ANSWERED;
    }
    DestroyWindow(owner);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
